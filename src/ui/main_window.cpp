#include "ui/main_window.h"
#include "core/share_link_parser.h"
#include "application/port_allocator.h"
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QToolBar>
#include <QVBoxLayout>

namespace coredeck {
MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("CoreDeck"));
    resize(1100, 680);
    const QString dataDirectory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (!QDir().mkpath(dataDirectory)) {
        QMessageBox::critical(this, QStringLiteral("CoreDeck storage error"),
            QStringLiteral("Could not create the application data directory."));
    } else {
        const QString databasePath = dataDirectory + QStringLiteral("/coredeck.sqlite");
        repository_ = std::make_unique<InstanceRepository>(databasePath);
        profileRepository_ = std::make_unique<ProfileRepository>(databasePath);
        if (!repository_->isOpen() || !profileRepository_->isOpen()) {
            const QString error = repository_->isOpen() ? profileRepository_->lastError() : repository_->lastError();
            QMessageBox::critical(this, QStringLiteral("CoreDeck database error"), error);
        } else if (!repository_->resetTransientStates()) {
            QMessageBox::critical(this, QStringLiteral("CoreDeck database error"), repository_->lastError());
        } else {
            const auto savedInstances = repository_->all();
            for (const auto& item : savedInstances) {
                QString error;
                if (!registry_.add(item, &error))
                    QMessageBox::warning(this, QStringLiteral("Invalid saved Instance"),
                        item.name + QStringLiteral(": ") + error);
            }
            if (savedInstances.isEmpty()) {
                Instance initial; initial.name = QStringLiteral("Default");
                QString error;
                if (!registry_.add(initial, &error) || !repository_->save(initial)) {
                    registry_.remove(initial.id);
                    QMessageBox::warning(this, QStringLiteral("Default Instance"),
                        error.isEmpty() ? repository_->lastError() : error);
                }
            }
        }
    }

    auto* toolbar = addToolBar(QStringLiteral("CoreDeck"));
    toolbar->setMovable(false);
    QAction* addInstanceAction = toolbar->addAction(QStringLiteral("Add Instance"));
    QAction* removeInstanceAction = toolbar->addAction(QStringLiteral("Remove Instance"));
    toolbar->addSeparator();
    QAction* addProfileAction = toolbar->addAction(QStringLiteral("New Profile"));
    QAction* addServerAction = toolbar->addAction(QStringLiteral("Add Server"));
    QAction* importAction = toolbar->addAction(QStringLiteral("Import Links"));
    QAction* removeServerAction = toolbar->addAction(QStringLiteral("Remove Server"));
    connect(addInstanceAction,&QAction::triggered,this,[this]{addInstance();});
    connect(removeInstanceAction,&QAction::triggered,this,[this]{removeSelectedInstance();});
    connect(addProfileAction,&QAction::triggered,this,[this]{addProfile();});
    connect(addServerAction,&QAction::triggered,this,[this]{addServer();});
    connect(importAction,&QAction::triggered,this,[this]{importServerLinks();});
    connect(removeServerAction,&QAction::triggered,this,[this]{removeSelectedServer();});

    workspaceTabs_ = new QTabWidget(this);
    instanceTable_ = new QTableWidget(this);
    instanceTable_->setColumnCount(5);
    instanceTable_->setHorizontalHeaderLabels({QStringLiteral("Name"),QStringLiteral("Core"),
        QStringLiteral("SOCKS Port"),QStringLiteral("HTTP Port"),QStringLiteral("State")});
    instanceTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    instanceTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    instanceTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    instanceTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    workspaceTabs_->addTab(instanceTable_,QStringLiteral("Instances"));
    setCentralWidget(workspaceTabs_);
    statusBar()->showMessage(QStringLiteral("Instance storage and Profile workspaces are available; core runtime is not started yet."));
    refreshInstances();
    if (repository_) {
        const QUuid lastActive(repository_->setting(QStringLiteral("last_active_instance")));
        for(int row=0;row<instanceTable_->rowCount();++row)
            if(QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString())==lastActive){instanceTable_->setCurrentCell(row,0);break;}
    }
    connect(instanceTable_,&QTableWidget::currentCellChanged,this,[this](int row,int,int,int){
        if(!repository_||row<0||!instanceTable_->item(row,0))return;
        repository_->setSetting(QStringLiteral("last_active_instance"),instanceTable_->item(row,0)->data(Qt::UserRole).toString());
    });
    loadProfiles();
}
void MainWindow::refreshInstances() {
    const auto instances=registry_.all();instanceTable_->setRowCount(static_cast<int>(instances.size()));
    for(qsizetype row=0;row<instances.size();++row){
        const auto& item=instances.at(row);const int r=static_cast<int>(row);
        instanceTable_->setItem(r,0,new QTableWidgetItem(item.name));
        instanceTable_->setItem(r,1,new QTableWidgetItem(coreTypeName(item.coreType)));
        instanceTable_->setItem(r,2,new QTableWidgetItem(QString::number(item.socksPort)));
        instanceTable_->setItem(r,3,new QTableWidgetItem(QString::number(item.httpPort)));
        instanceTable_->setItem(r,4,new QTableWidgetItem(instanceStateName(item.state)));
        instanceTable_->item(r,0)->setData(Qt::UserRole,item.id.toString(QUuid::WithoutBraces));
    }
}
void MainWindow::addInstance() {
    if(!repository_||!repository_->isOpen()){QMessageBox::warning(this,QStringLiteral("Storage unavailable"),QStringLiteral("The database is unavailable."));return;}
    bool accepted=false;const QString name=QInputDialog::getText(this,QStringLiteral("New Instance"),QStringLiteral("Instance name:"),QLineEdit::Normal,QString(),&accepted);
    if(!accepted)return;
    PortAllocator allocator;const auto ports=allocator.findAvailable(registry_.all());
    if(!ports){QMessageBox::critical(this,QStringLiteral("No free ports"),QStringLiteral("No available adjacent SOCKS/HTTP port pair was found."));return;}
    Instance item;item.name=name;item.socksPort=ports->socks;item.httpPort=ports->http;
    QString error;if(!registry_.add(item,&error)){QMessageBox::warning(this,QStringLiteral("Cannot add Instance"),error);return;}
    if(!repository_->save(item)){registry_.remove(item.id);QMessageBox::critical(this,QStringLiteral("Cannot save Instance"),repository_->lastError());return;}
    refreshInstances();
}
void MainWindow::removeSelectedInstance() {
    const int row=instanceTable_->currentRow();if(row<0)return;
    const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());
    const Instance* selected=registry_.find(id);if(!selected)return;
    if(selected->state!=InstanceState::Stopped&&selected->state!=InstanceState::Failed){QMessageBox::warning(this,QStringLiteral("Instance is active"),QStringLiteral("Stop the Instance before removing it."));return;}
    if(!repository_||!repository_->remove(id)){QMessageBox::critical(this,QStringLiteral("Cannot update database"),repository_?repository_->lastError():QStringLiteral("Database is unavailable."));return;}
    QString error;if(!registry_.remove(id,&error)){QMessageBox::warning(this,QStringLiteral("Cannot remove Instance"),error);return;}
    const auto remaining=registry_.all();repository_->setSetting(QStringLiteral("last_active_instance"),remaining.isEmpty()?QString():remaining.first().id.toString());
    refreshInstances();
}
void MainWindow::loadProfiles() {
    if(!profileRepository_||!profileRepository_->isOpen())return;
    auto profiles=profileRepository_->profiles();
    if(profiles.isEmpty()){
        Profile initial;initial.name=QStringLiteral("Default");
        if(profileRepository_->saveProfile(initial))profiles.append(initial);
    }
    for(const auto& profile:profiles)addProfileTab(profile);
}
void MainWindow::addProfileTab(const Profile& profile) {
    auto* page=new QWidget(workspaceTabs_);auto* layout=new QVBoxLayout(page);
    auto* table=new QTableWidget(page);table->setColumnCount(5);
    table->setHorizontalHeaderLabels({QStringLiteral("Server"),QStringLiteral("Protocol"),QStringLiteral("Address"),QStringLiteral("Port"),QStringLiteral("Enabled")});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);layout->addWidget(table);
    page->setProperty("profileId",profile.id.toString(QUuid::WithoutBraces));
    profileTables_.insert(profile.id.toString(QUuid::WithoutBraces),table);
    workspaceTabs_->addTab(page,profile.name);
    refreshProfileServers(profile.id);
}
void MainWindow::addProfile() {
    if(!profileRepository_)return;
    bool accepted=false;const QString name=QInputDialog::getText(this,QStringLiteral("New Profile"),QStringLiteral("Profile name:"),QLineEdit::Normal,QString(),&accepted);
    if(!accepted)return;
    Profile profile;profile.name=name;
    if(!profileRepository_->saveProfile(profile)){QMessageBox::warning(this,QStringLiteral("Cannot create Profile"),profileRepository_->lastError());return;}
    addProfileTab(profile);workspaceTabs_->setCurrentIndex(workspaceTabs_->count()-1);
}
QUuid MainWindow::activeProfileId() const {
    if(!workspaceTabs_||workspaceTabs_->currentIndex()==0)return {};
    return QUuid(workspaceTabs_->currentWidget()->property("profileId").toString());
}
void MainWindow::refreshProfileServers(const QUuid& profileId) {
    if(!profileRepository_)return;
    auto* table=profileTables_.value(profileId.toString(QUuid::WithoutBraces),nullptr);if(!table)return;
    const auto servers=profileRepository_->servers(profileId);table->setRowCount(servers.size());
    for(qsizetype row=0;row<servers.size();++row){
        const auto& server=servers.at(row);const int r=static_cast<int>(row);
        table->setItem(r,0,new QTableWidgetItem(server.name));table->setItem(r,1,new QTableWidgetItem(server.protocol));
        table->setItem(r,2,new QTableWidgetItem(server.address));table->setItem(r,3,new QTableWidgetItem(QString::number(server.port)));
        table->setItem(r,4,new QTableWidgetItem(server.enabled?QStringLiteral("Yes"):QStringLiteral("No")));
        table->item(r,0)->setData(Qt::UserRole,server.id.toString(QUuid::WithoutBraces));
    }
}
void MainWindow::addServer() {
    const QUuid profileId=activeProfileId();
    if(profileId.isNull()||!profileRepository_){QMessageBox::information(this,QStringLiteral("Select a Profile"),QStringLiteral("Open a Profile tab before adding a server."));return;}
    QDialog dialog(this);dialog.setWindowTitle(QStringLiteral("Add Server"));
    QFormLayout form(&dialog);QLineEdit name(&dialog),address(&dialog);QComboBox protocol(&dialog);QSpinBox port(&dialog);
    protocol.addItems({QStringLiteral("vless"),QStringLiteral("vmess"),QStringLiteral("trojan"),QStringLiteral("shadowsocks"),QStringLiteral("socks"),QStringLiteral("http")});
    port.setRange(1,65535);port.setValue(443);
    form.addRow(QStringLiteral("Name"),&name);form.addRow(QStringLiteral("Protocol"),&protocol);
    form.addRow(QStringLiteral("Address"),&address);form.addRow(QStringLiteral("Port"),&port);
    QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dialog);form.addRow(&buttons);
    connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if(dialog.exec()!=QDialog::Accepted)return;
    Server server;server.profileId=profileId;server.name=name.text();server.protocol=protocol.currentText();server.address=address.text();server.port=static_cast<quint16>(port.value());
    if(!profileRepository_->saveServer(server)){QMessageBox::warning(this,QStringLiteral("Cannot save Server"),profileRepository_->lastError());return;}
    refreshProfileServers(profileId);
}
void MainWindow::importServerLinks() {
    const QUuid profileId=activeProfileId();
    if(profileId.isNull()||!profileRepository_){QMessageBox::information(this,QStringLiteral("Select a Profile"),QStringLiteral("Open a Profile tab before importing links."));return;}
    bool accepted=false;const QString text=QInputDialog::getMultiLineText(this,QStringLiteral("Import share links"),QStringLiteral("Paste one or more VLESS, VMess, Trojan, or Shadowsocks links:"),QString(),&accepted);
    if(!accepted||text.trimmed().isEmpty())return;
    ShareLinkParser parser;const auto results=parser.parseMany(text,profileId);int imported=0;QStringList errors;
    for(qsizetype i=0;i<results.size();++i){
        const auto& result=results.at(i);
        if(!result.server){errors.append(QStringLiteral("Line %1: %2").arg(i+1).arg(result.error));continue;}
        if(!profileRepository_->saveServer(*result.server)){errors.append(QStringLiteral("Line %1: %2").arg(i+1).arg(profileRepository_->lastError()));continue;}
        ++imported;
    }
    refreshProfileServers(profileId);
    QString summary=QStringLiteral("Imported %1 server(s).").arg(imported);
    if(!errors.isEmpty())summary+=QStringLiteral("\n\n")+errors.join(QLatin1Char('\n'));
    QMessageBox::information(this,QStringLiteral("Import results"),summary);
}
void MainWindow::removeSelectedServer() {
    const QUuid profileId=activeProfileId();if(profileId.isNull()||!profileRepository_)return;
    auto* table=profileTables_.value(profileId.toString(QUuid::WithoutBraces),nullptr);if(!table)return;
    const int row=table->currentRow();if(row<0)return;
    const QUuid id(table->item(row,0)->data(Qt::UserRole).toString());
    if(!profileRepository_->removeServer(id)){QMessageBox::warning(this,QStringLiteral("Cannot remove Server"),profileRepository_->lastError());return;}
    refreshProfileServers(profileId);
}
} // namespace coredeck
