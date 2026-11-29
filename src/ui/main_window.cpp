#include "ui/main_window.h"
#include "core/share_link_parser.h"
#include "application/port_allocator.h"
#include <QAction>
#include <QCheckBox>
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
    setWindowTitle(QStringLiteral("CoreDeck")); resize(1100,680);
    const QString dataDirectory=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if(!QDir().mkpath(dataDirectory)) QMessageBox::critical(this,QStringLiteral("Storage error"),QStringLiteral("Could not create the application data directory."));
    else {
        const QString path=dataDirectory+QStringLiteral("/coredeck.sqlite");
        repository_=std::make_unique<InstanceRepository>(path);
        profileRepository_=std::make_unique<ProfileRepository>(path);
        if(!repository_->isOpen()||!profileRepository_->isOpen()){
            const QString error=repository_->isOpen()?profileRepository_->lastError():repository_->lastError();
            QMessageBox::critical(this,QStringLiteral("Database error"),error);
        } else if(!repository_->resetTransientStates()) QMessageBox::critical(this,QStringLiteral("Database error"),repository_->lastError());
        else {
            const auto saved=repository_->all();
            for(const auto& item:saved){QString error;if(!registry_.add(item,&error))QMessageBox::warning(this,QStringLiteral("Invalid saved Instance"),item.name+QStringLiteral(": ")+error);}
            if(saved.isEmpty()){Instance initial;initial.name=QStringLiteral("Default");QString error;if(!registry_.add(initial,&error)||!repository_->save(initial)){registry_.remove(initial.id);QMessageBox::warning(this,QStringLiteral("Default Instance"),error.isEmpty()?repository_->lastError():error);}}
        }
    }
    auto* toolbar=addToolBar(QStringLiteral("CoreDeck"));toolbar->setMovable(false);
    const auto action=[toolbar](const QString& label){return toolbar->addAction(label);};
    auto* addInstanceAction=action(QStringLiteral("Add Instance"));
    auto* removeInstanceAction=action(QStringLiteral("Remove Instance"));
    toolbar->addSeparator();
    auto* addProfileAction=action(QStringLiteral("New Profile"));
    auto* addServerAction=action(QStringLiteral("Add Server"));
    auto* importAction=action(QStringLiteral("Import Links"));
    auto* removeServerAction=action(QStringLiteral("Remove Server"));
    auto* addSubscriptionAction=action(QStringLiteral("Add Subscription"));
    auto* removeSubscriptionAction=action(QStringLiteral("Remove Subscription"));
    connect(addInstanceAction,&QAction::triggered,this,[this]{addInstance();});
    connect(removeInstanceAction,&QAction::triggered,this,[this]{removeSelectedInstance();});
    connect(addProfileAction,&QAction::triggered,this,[this]{addProfile();});
    connect(addServerAction,&QAction::triggered,this,[this]{addServer();});
    connect(importAction,&QAction::triggered,this,[this]{importServerLinks();});
    connect(removeServerAction,&QAction::triggered,this,[this]{removeSelectedServer();});
    connect(addSubscriptionAction,&QAction::triggered,this,[this]{addSubscription();});
    connect(removeSubscriptionAction,&QAction::triggered,this,[this]{removeSelectedSubscription();});

    workspaceTabs_=new QTabWidget(this);instanceTable_=new QTableWidget(this);
    instanceTable_->setColumnCount(5);
    instanceTable_->setHorizontalHeaderLabels({QStringLiteral("Name"),QStringLiteral("Core"),QStringLiteral("SOCKS Port"),QStringLiteral("HTTP Port"),QStringLiteral("State")});
    instanceTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    instanceTable_->setSelectionBehavior(QAbstractItemView::SelectRows);instanceTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    instanceTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    workspaceTabs_->addTab(instanceTable_,QStringLiteral("Instances"));setCentralWidget(workspaceTabs_);
    statusBar()->showMessage(QStringLiteral("Profiles and servers are stored locally; core runtime is not started yet."));
    refreshInstances();
    if(repository_){const QUuid last(repository_->setting(QStringLiteral("last_active_instance")));for(int row=0;row<instanceTable_->rowCount();++row)if(QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString())==last){instanceTable_->setCurrentCell(row,0);break;}}
    connect(instanceTable_,&QTableWidget::currentCellChanged,this,[this](int row,int,int,int){if(repository_&&row>=0&&instanceTable_->item(row,0))repository_->setSetting(QStringLiteral("last_active_instance"),instanceTable_->item(row,0)->data(Qt::UserRole).toString());});
    loadProfiles();
}
void MainWindow::refreshInstances(){
    const auto list=registry_.all();instanceTable_->setRowCount(static_cast<int>(list.size()));
    for(qsizetype i=0;i<list.size();++i){const auto& item=list.at(i);const int r=static_cast<int>(i);
        instanceTable_->setItem(r,0,new QTableWidgetItem(item.name));instanceTable_->setItem(r,1,new QTableWidgetItem(coreTypeName(item.coreType)));
        instanceTable_->setItem(r,2,new QTableWidgetItem(QString::number(item.socksPort)));instanceTable_->setItem(r,3,new QTableWidgetItem(QString::number(item.httpPort)));
        instanceTable_->setItem(r,4,new QTableWidgetItem(instanceStateName(item.state)));instanceTable_->item(r,0)->setData(Qt::UserRole,item.id.toString(QUuid::WithoutBraces));}
}
void MainWindow::addInstance(){
    if(!repository_||!repository_->isOpen())return;bool ok=false;
    const QString name=QInputDialog::getText(this,QStringLiteral("New Instance"),QStringLiteral("Instance name:"),QLineEdit::Normal,{},&ok);if(!ok)return;
    PortAllocator allocator;const auto pair=allocator.findAvailable(registry_.all());if(!pair){QMessageBox::critical(this,QStringLiteral("No free ports"),QStringLiteral("No available adjacent port pair found."));return;}
    Instance item;item.name=name;item.socksPort=pair->socks;item.httpPort=pair->http;QString error;
    if(!registry_.add(item,&error)){QMessageBox::warning(this,QStringLiteral("Cannot add Instance"),error);return;}
    if(!repository_->save(item)){registry_.remove(item.id);QMessageBox::critical(this,QStringLiteral("Database error"),repository_->lastError());return;}refreshInstances();
}
void MainWindow::removeSelectedInstance(){
    const int row=instanceTable_->currentRow();if(row<0)return;const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());
    const Instance* item=registry_.find(id);if(!item)return;
    if(item->state!=InstanceState::Stopped&&item->state!=InstanceState::Failed){QMessageBox::warning(this,QStringLiteral("Instance active"),QStringLiteral("Stop the Instance before removing it."));return;}
    if(!repository_||!repository_->remove(id)){QMessageBox::critical(this,QStringLiteral("Database error"),repository_?repository_->lastError():QStringLiteral("Database unavailable."));return;}
    QString error;if(!registry_.remove(id,&error)){QMessageBox::warning(this,QStringLiteral("Cannot remove"),error);return;}
    const auto left=registry_.all();repository_->setSetting(QStringLiteral("last_active_instance"),left.isEmpty()?QString():left.first().id.toString());refreshInstances();
}
void MainWindow::loadProfiles(){
    if(!profileRepository_||!profileRepository_->isOpen())return;auto list=profileRepository_->profiles();
    if(list.isEmpty()){Profile initial;initial.name=QStringLiteral("Default");if(profileRepository_->saveProfile(initial))list.append(initial);}
    for(const auto& profile:list)addProfileTab(profile);
}
void MainWindow::addProfileTab(const Profile& profile){
    auto* page=new QWidget(workspaceTabs_);auto* outer=new QVBoxLayout(page);auto* tabs=new QTabWidget(page);
    auto makeTable=[tabs](const QStringList& headers){auto* table=new QTableWidget(tabs);table->setColumnCount(headers.size());table->setHorizontalHeaderLabels(headers);table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);table->setSelectionBehavior(QAbstractItemView::SelectRows);table->setSelectionMode(QAbstractItemView::SingleSelection);table->setEditTriggers(QAbstractItemView::NoEditTriggers);return table;};
    auto* servers=makeTable({QStringLiteral("Server"),QStringLiteral("Protocol"),QStringLiteral("Address"),QStringLiteral("Port"),QStringLiteral("Enabled")});
    auto* subscriptions=makeTable({QStringLiteral("Subscription"),QStringLiteral("URL"),QStringLiteral("Enabled"),QStringLiteral("Interval (min)"),QStringLiteral("Last updated")});
    tabs->addTab(servers,QStringLiteral("Servers"));tabs->addTab(subscriptions,QStringLiteral("Subscriptions"));outer->addWidget(tabs);
    page->setProperty("profileId",profile.id.toString(QUuid::WithoutBraces));
    const QString key=profile.id.toString(QUuid::WithoutBraces);profileTables_.insert(key,servers);subscriptionTables_.insert(key,subscriptions);
    workspaceTabs_->addTab(page,profile.name);refreshProfileServers(profile.id);refreshProfileSubscriptions(profile.id);
}
void MainWindow::addProfile(){
    if(!profileRepository_)return;bool ok=false;const QString name=QInputDialog::getText(this,QStringLiteral("New Profile"),QStringLiteral("Profile name:"),QLineEdit::Normal,{},&ok);if(!ok)return;
    Profile profile;profile.name=name;if(!profileRepository_->saveProfile(profile)){QMessageBox::warning(this,QStringLiteral("Cannot create Profile"),profileRepository_->lastError());return;}
    addProfileTab(profile);workspaceTabs_->setCurrentIndex(workspaceTabs_->count()-1);
}
QUuid MainWindow::activeProfileId()const{
    if(!workspaceTabs_||workspaceTabs_->currentIndex()==0)return {};return QUuid(workspaceTabs_->currentWidget()->property("profileId").toString());
}
void MainWindow::refreshProfileServers(const QUuid& id){
    if(!profileRepository_)return;auto* table=profileTables_.value(id.toString(QUuid::WithoutBraces),nullptr);if(!table)return;
    const auto list=profileRepository_->servers(id);table->setRowCount(list.size());
    for(qsizetype i=0;i<list.size();++i){const auto& s=list.at(i);const int r=static_cast<int>(i);table->setItem(r,0,new QTableWidgetItem(s.name));table->setItem(r,1,new QTableWidgetItem(s.protocol));table->setItem(r,2,new QTableWidgetItem(s.address));table->setItem(r,3,new QTableWidgetItem(QString::number(s.port)));table->setItem(r,4,new QTableWidgetItem(s.enabled?QStringLiteral("Yes"):QStringLiteral("No")));table->item(r,0)->setData(Qt::UserRole,s.id.toString(QUuid::WithoutBraces));}
}
void MainWindow::refreshProfileSubscriptions(const QUuid& id){
    if(!profileRepository_)return;auto* table=subscriptionTables_.value(id.toString(QUuid::WithoutBraces),nullptr);if(!table)return;
    const auto list=profileRepository_->subscriptions(id);table->setRowCount(list.size());
    for(qsizetype i=0;i<list.size();++i){const auto& s=list.at(i);const int r=static_cast<int>(i);table->setItem(r,0,new QTableWidgetItem(s.name));table->setItem(r,1,new QTableWidgetItem(s.url));table->setItem(r,2,new QTableWidgetItem(s.enabled?QStringLiteral("Yes"):QStringLiteral("No")));table->setItem(r,3,new QTableWidgetItem(QString::number(s.updateIntervalMinutes)));table->setItem(r,4,new QTableWidgetItem(s.lastUpdatedUtc));table->item(r,0)->setData(Qt::UserRole,s.id.toString(QUuid::WithoutBraces));}
}
void MainWindow::addServer(){
    const QUuid profileId=activeProfileId();if(profileId.isNull()||!profileRepository_){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open a Profile tab first."));return;}
    QDialog dialog(this);dialog.setWindowTitle(QStringLiteral("Add Server"));QFormLayout form(&dialog);QLineEdit name(&dialog),address(&dialog);QComboBox protocol(&dialog);QSpinBox port(&dialog);
    protocol.addItems({QStringLiteral("vless"),QStringLiteral("vmess"),QStringLiteral("trojan"),QStringLiteral("shadowsocks"),QStringLiteral("socks"),QStringLiteral("http")});port.setRange(1,65535);port.setValue(443);
    form.addRow(QStringLiteral("Name"),&name);form.addRow(QStringLiteral("Protocol"),&protocol);form.addRow(QStringLiteral("Address"),&address);form.addRow(QStringLiteral("Port"),&port);
    QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dialog);form.addRow(&buttons);connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if(dialog.exec()!=QDialog::Accepted)return;Server server;server.profileId=profileId;server.name=name.text();server.protocol=protocol.currentText();server.address=address.text();server.port=static_cast<quint16>(port.value());
    if(!profileRepository_->saveServer(server)){QMessageBox::warning(this,QStringLiteral("Cannot save Server"),profileRepository_->lastError());return;}refreshProfileServers(profileId);
}
void MainWindow::importServerLinks(){
    const QUuid profileId=activeProfileId();if(profileId.isNull()||!profileRepository_){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open a Profile tab first."));return;}
    bool ok=false;const QString text=QInputDialog::getMultiLineText(this,QStringLiteral("Import share links"),QStringLiteral("Paste VLESS, VMess, Trojan, or Shadowsocks links:"),{},&ok);if(!ok||text.trimmed().isEmpty())return;
    ShareLinkParser parser;const auto results=parser.parseMany(text,profileId);int imported=0;QStringList errors;
    for(qsizetype i=0;i<results.size();++i){const auto& r=results.at(i);if(!r.server){errors.append(QStringLiteral("Line %1: %2").arg(i+1).arg(r.error));continue;}if(!profileRepository_->saveServer(*r.server)){errors.append(QStringLiteral("Line %1: %2").arg(i+1).arg(profileRepository_->lastError()));continue;}++imported;}
    refreshProfileServers(profileId);QString summary=QStringLiteral("Imported %1 server(s).").arg(imported);if(!errors.isEmpty())summary+=QStringLiteral("\n\n")+errors.join(QLatin1Char('\n'));QMessageBox::information(this,QStringLiteral("Import results"),summary);
}
void MainWindow::removeSelectedServer(){
    const QUuid id=activeProfileId();if(id.isNull()||!profileRepository_)return;auto* table=profileTables_.value(id.toString(QUuid::WithoutBraces),nullptr);if(!table||table->currentRow()<0)return;
    const QUuid serverId(table->item(table->currentRow(),0)->data(Qt::UserRole).toString());if(!profileRepository_->removeServer(serverId)){QMessageBox::warning(this,QStringLiteral("Cannot remove Server"),profileRepository_->lastError());return;}refreshProfileServers(id);
}
void MainWindow::addSubscription(){
    const QUuid profileId=activeProfileId();if(profileId.isNull()||!profileRepository_){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open a Profile tab first."));return;}
    QDialog dialog(this);dialog.setWindowTitle(QStringLiteral("Add Subscription"));QFormLayout form(&dialog);QLineEdit name(&dialog),url(&dialog);QSpinBox interval(&dialog);QCheckBox enabled(&dialog);
    interval.setRange(5,10080);interval.setValue(360);enabled.setChecked(true);
    form.addRow(QStringLiteral("Name"),&name);form.addRow(QStringLiteral("HTTP(S) URL"),&url);form.addRow(QStringLiteral("Update interval (minutes)"),&interval);form.addRow(QStringLiteral("Enabled"),&enabled);
    QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dialog);form.addRow(&buttons);connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if(dialog.exec()!=QDialog::Accepted)return;Subscription item;item.profileId=profileId;item.name=name.text();item.url=url.text();item.updateIntervalMinutes=interval.value();item.enabled=enabled.isChecked();
    if(!profileRepository_->saveSubscription(item)){QMessageBox::warning(this,QStringLiteral("Cannot save Subscription"),profileRepository_->lastError());return;}refreshProfileSubscriptions(profileId);
}
void MainWindow::removeSelectedSubscription(){
    const QUuid id=activeProfileId();if(id.isNull()||!profileRepository_)return;auto* table=subscriptionTables_.value(id.toString(QUuid::WithoutBraces),nullptr);if(!table||table->currentRow()<0)return;
    const QUuid subscriptionId(table->item(table->currentRow(),0)->data(Qt::UserRole).toString());if(!profileRepository_->removeSubscription(subscriptionId)){QMessageBox::warning(this,QStringLiteral("Cannot remove Subscription"),profileRepository_->lastError());return;}refreshProfileSubscriptions(id);
}
} // namespace coredeck
