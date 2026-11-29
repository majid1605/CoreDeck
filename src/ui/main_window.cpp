#include "ui/main_window.h"
#include "core/share_link_parser.h"
#include "application/port_allocator.h"
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QToolBar>
#include <QUrl>
#include <QVBoxLayout>

namespace coredeck {
namespace {
QString decodeSubscriptionPayload(const QByteArray& data) {
    QString text=QString::fromUtf8(data).trimmed();
    if(text.contains(QStringLiteral("://")))return text;
    QByteArray encoded=text.toLatin1();while(encoded.size()%4!=0)encoded.append('=');
    const QByteArray decoded=QByteArray::fromBase64(encoded,QByteArray::Base64UrlEncoding|QByteArray::AbortOnBase64DecodingErrors);
    const QString candidate=QString::fromUtf8(decoded).trimmed();
    return candidate.contains(QStringLiteral("://"))?candidate:text;
}
}
MainWindow::MainWindow(QWidget* parent):QMainWindow(parent){
    setWindowTitle(QStringLiteral("CoreDeck"));resize(1100,680);
    const QString dataDirectory=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if(!QDir().mkpath(dataDirectory))QMessageBox::critical(this,QStringLiteral("Storage error"),QStringLiteral("Could not create the application data directory."));
    else{
        const QString path=dataDirectory+QStringLiteral("/coredeck.sqlite");
        repository_=std::make_unique<InstanceRepository>(path);profileRepository_=std::make_unique<ProfileRepository>(path);
        if(!repository_->isOpen()||!profileRepository_->isOpen()){const QString error=repository_->isOpen()?profileRepository_->lastError():repository_->lastError();QMessageBox::critical(this,QStringLiteral("Database error"),error);}
        else if(!repository_->resetTransientStates())QMessageBox::critical(this,QStringLiteral("Database error"),repository_->lastError());
        else{const auto saved=repository_->all();for(const auto& item:saved){QString error;if(!registry_.add(item,&error))QMessageBox::warning(this,QStringLiteral("Invalid saved Instance"),item.name+QStringLiteral(": ")+error);}
            if(saved.isEmpty()){Instance initial;initial.name=QStringLiteral("Default");QString error;if(!registry_.add(initial,&error)||!repository_->save(initial)){registry_.remove(initial.id);QMessageBox::warning(this,QStringLiteral("Default Instance"),error.isEmpty()?repository_->lastError():error);}}}
    }
    networkManager_=new QNetworkAccessManager(this);
    auto* toolbar=addToolBar(QStringLiteral("CoreDeck"));toolbar->setMovable(false);const auto action=[toolbar](const QString& label){return toolbar->addAction(label);};
    auto* addInstanceAction=action(QStringLiteral("Add Instance"));auto* removeInstanceAction=action(QStringLiteral("Remove Instance"));toolbar->addSeparator();
    auto* addProfileAction=action(QStringLiteral("New Profile"));auto* addServerAction=action(QStringLiteral("Add Server"));auto* importAction=action(QStringLiteral("Import Links"));auto* removeServerAction=action(QStringLiteral("Remove Server"));
    auto* addSubscriptionAction=action(QStringLiteral("Add Subscription"));auto* removeSubscriptionAction=action(QStringLiteral("Remove Subscription"));auto* refreshSubscriptionsAction=action(QStringLiteral("Refresh Subscriptions"));
    connect(addInstanceAction,&QAction::triggered,this,[this]{addInstance();});connect(removeInstanceAction,&QAction::triggered,this,[this]{removeSelectedInstance();});
    connect(addProfileAction,&QAction::triggered,this,[this]{addProfile();});connect(addServerAction,&QAction::triggered,this,[this]{addServer();});connect(importAction,&QAction::triggered,this,[this]{importServerLinks();});connect(removeServerAction,&QAction::triggered,this,[this]{removeSelectedServer();});
    connect(addSubscriptionAction,&QAction::triggered,this,[this]{addSubscription();});connect(removeSubscriptionAction,&QAction::triggered,this,[this]{removeSelectedSubscription();});connect(refreshSubscriptionsAction,&QAction::triggered,this,[this]{refreshSubscriptions();});
    workspaceTabs_=new QTabWidget(this);instanceTable_=new QTableWidget(this);instanceTable_->setColumnCount(5);
    instanceTable_->setHorizontalHeaderLabels({QStringLiteral("Name"),QStringLiteral("Core"),QStringLiteral("SOCKS Port"),QStringLiteral("HTTP Port"),QStringLiteral("State")});
    instanceTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);instanceTable_->setSelectionBehavior(QAbstractItemView::SelectRows);instanceTable_->setSelectionMode(QAbstractItemView::SingleSelection);instanceTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    workspaceTabs_->addTab(instanceTable_,QStringLiteral("Instances"));setCentralWidget(workspaceTabs_);statusBar()->showMessage(QStringLiteral("Profile data is local; Xray process control is not wired yet."));refreshInstances();
    if(repository_){const QUuid last(repository_->setting(QStringLiteral("last_active_instance")));for(int row=0;row<instanceTable_->rowCount();++row)if(QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString())==last){instanceTable_->setCurrentCell(row,0);break;}}
    connect(instanceTable_,&QTableWidget::currentCellChanged,this,[this](int row,int,int,int){if(repository_&&row>=0&&instanceTable_->item(row,0))repository_->setSetting(QStringLiteral("last_active_instance"),instanceTable_->item(row,0)->data(Qt::UserRole).toString());});
    loadProfiles();
}
void MainWindow::refreshInstances(){const auto list=registry_.all();instanceTable_->setRowCount(static_cast<int>(list.size()));for(qsizetype i=0;i<list.size();++i){const auto& x=list.at(i);const int r=static_cast<int>(i);instanceTable_->setItem(r,0,new QTableWidgetItem(x.name));instanceTable_->setItem(r,1,new QTableWidgetItem(coreTypeName(x.coreType)));instanceTable_->setItem(r,2,new QTableWidgetItem(QString::number(x.socksPort)));instanceTable_->setItem(r,3,new QTableWidgetItem(QString::number(x.httpPort)));instanceTable_->setItem(r,4,new QTableWidgetItem(instanceStateName(x.state)));instanceTable_->item(r,0)->setData(Qt::UserRole,x.id.toString(QUuid::WithoutBraces));}}
void MainWindow::addInstance(){if(!repository_||!repository_->isOpen())return;bool ok=false;const QString name=QInputDialog::getText(this,QStringLiteral("New Instance"),QStringLiteral("Instance name:"),QLineEdit::Normal,{},&ok);if(!ok)return;PortAllocator allocator;const auto pair=allocator.findAvailable(registry_.all());if(!pair){QMessageBox::critical(this,QStringLiteral("No free ports"),QStringLiteral("No available adjacent port pair found."));return;}Instance x;x.name=name;x.socksPort=pair->socks;x.httpPort=pair->http;QString error;if(!registry_.add(x,&error)){QMessageBox::warning(this,QStringLiteral("Cannot add Instance"),error);return;}if(!repository_->save(x)){registry_.remove(x.id);QMessageBox::critical(this,QStringLiteral("Database error"),repository_->lastError());return;}refreshInstances();}
void MainWindow::removeSelectedInstance(){const int row=instanceTable_->currentRow();if(row<0)return;const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());const Instance* x=registry_.find(id);if(!x)return;if(x->state!=InstanceState::Stopped&&x->state!=InstanceState::Failed){QMessageBox::warning(this,QStringLiteral("Instance active"),QStringLiteral("Stop the Instance before removing it."));return;}if(!repository_||!repository_->remove(id)){QMessageBox::critical(this,QStringLiteral("Database error"),repository_?repository_->lastError():QStringLiteral("Database unavailable."));return;}QString error;if(!registry_.remove(id,&error)){QMessageBox::warning(this,QStringLiteral("Cannot remove"),error);return;}const auto left=registry_.all();repository_->setSetting(QStringLiteral("last_active_instance"),left.isEmpty()?QString():left.first().id.toString());refreshInstances();}
void MainWindow::loadProfiles(){if(!profileRepository_||!profileRepository_->isOpen())return;auto list=profileRepository_->profiles();if(list.isEmpty()){Profile initial;initial.name=QStringLiteral("Default");if(profileRepository_->saveProfile(initial))list.append(initial);}for(const auto& x:list)addProfileTab(x);}
void MainWindow::addProfileTab(const Profile& profile){auto* page=new QWidget(workspaceTabs_);auto* outer=new QVBoxLayout(page);auto* tabs=new QTabWidget(page);auto make=[tabs](const QStringList& headers){auto* t=new QTableWidget(tabs);t->setColumnCount(headers.size());t->setHorizontalHeaderLabels(headers);t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);t->setSelectionBehavior(QAbstractItemView::SelectRows);t->setSelectionMode(QAbstractItemView::SingleSelection);t->setEditTriggers(QAbstractItemView::NoEditTriggers);return t;};auto* servers=make({QStringLiteral("Server"),QStringLiteral("Protocol"),QStringLiteral("Address"),QStringLiteral("Port"),QStringLiteral("Enabled")});auto* subs=make({QStringLiteral("Subscription"),QStringLiteral("URL"),QStringLiteral("Enabled"),QStringLiteral("Interval (min)"),QStringLiteral("Last updated")});tabs->addTab(servers,QStringLiteral("Servers"));tabs->addTab(subs,QStringLiteral("Subscriptions"));outer->addWidget(tabs);page->setProperty("profileId",profile.id.toString(QUuid::WithoutBraces));const QString key=profile.id.toString(QUuid::WithoutBraces);profileTables_.insert(key,servers);subscriptionTables_.insert(key,subs);workspaceTabs_->addTab(page,profile.name);refreshProfileServers(profile.id);refreshProfileSubscriptions(profile.id);}
void MainWindow::addProfile(){if(!profileRepository_)return;bool ok=false;const QString name=QInputDialog::getText(this,QStringLiteral("New Profile"),QStringLiteral("Profile name:"),QLineEdit::Normal,{},&ok);if(!ok)return;Profile x;x.name=name;if(!profileRepository_->saveProfile(x)){QMessageBox::warning(this,QStringLiteral("Cannot create Profile"),profileRepository_->lastError());return;}addProfileTab(x);workspaceTabs_->setCurrentIndex(workspaceTabs_->count()-1);}
QUuid MainWindow::activeProfileId()const{if(!workspaceTabs_||workspaceTabs_->currentIndex()==0)return {};return QUuid(workspaceTabs_->currentWidget()->property("profileId").toString());}
void MainWindow::refreshProfileServers(const QUuid& id){if(!profileRepository_)return;auto* t=profileTables_.value(id.toString(QUuid::WithoutBraces),nullptr);if(!t)return;const auto list=profileRepository_->servers(id);t->setRowCount(list.size());for(qsizetype i=0;i<list.size();++i){const auto& x=list.at(i);const int r=static_cast<int>(i);t->setItem(r,0,new QTableWidgetItem(x.name));t->setItem(r,1,new QTableWidgetItem(x.protocol));t->setItem(r,2,new QTableWidgetItem(x.address));t->setItem(r,3,new QTableWidgetItem(QString::number(x.port)));t->setItem(r,4,new QTableWidgetItem(x.enabled?QStringLiteral("Yes"):QStringLiteral("No")));t->item(r,0)->setData(Qt::UserRole,x.id.toString(QUuid::WithoutBraces));}}
void MainWindow::refreshProfileSubscriptions(const QUuid& id){if(!profileRepository_)return;auto* t=subscriptionTables_.value(id.toString(QUuid::WithoutBraces),nullptr);if(!t)return;const auto list=profileRepository_->subscriptions(id);t->setRowCount(list.size());for(qsizetype i=0;i<list.size();++i){const auto& x=list.at(i);const int r=static_cast<int>(i);t->setItem(r,0,new QTableWidgetItem(x.name));t->setItem(r,1,new QTableWidgetItem(x.url));t->setItem(r,2,new QTableWidgetItem(x.enabled?QStringLiteral("Yes"):QStringLiteral("No")));t->setItem(r,3,new QTableWidgetItem(QString::number(x.updateIntervalMinutes)));t->setItem(r,4,new QTableWidgetItem(x.lastUpdatedUtc));t->item(r,0)->setData(Qt::UserRole,x.id.toString(QUuid::WithoutBraces));}}
void MainWindow::addServer(){const QUuid pid=activeProfileId();if(pid.isNull()||!profileRepository_){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open a Profile tab first."));return;}QDialog d(this);d.setWindowTitle(QStringLiteral("Add Server"));QFormLayout f(&d);QLineEdit name(&d),address(&d);QComboBox protocol(&d);QSpinBox port(&d);protocol.addItems({QStringLiteral("vless"),QStringLiteral("vmess"),QStringLiteral("trojan"),QStringLiteral("shadowsocks"),QStringLiteral("socks"),QStringLiteral("http")});port.setRange(1,65535);port.setValue(443);f.addRow(QStringLiteral("Name"),&name);f.addRow(QStringLiteral("Protocol"),&protocol);f.addRow(QStringLiteral("Address"),&address);f.addRow(QStringLiteral("Port"),&port);QDialogButtonBox b(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&d);f.addRow(&b);connect(&b,&QDialogButtonBox::accepted,&d,&QDialog::accept);connect(&b,&QDialogButtonBox::rejected,&d,&QDialog::reject);if(d.exec()!=QDialog::Accepted)return;Server x;x.profileId=pid;x.name=name.text();x.protocol=protocol.currentText();x.address=address.text();x.port=static_cast<quint16>(port.value());if(!profileRepository_->saveServer(x)){QMessageBox::warning(this,QStringLiteral("Cannot save Server"),profileRepository_->lastError());return;}refreshProfileServers(pid);}
void MainWindow::importServerLinks(){const QUuid pid=activeProfileId();if(pid.isNull()||!profileRepository_){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open a Profile tab first."));return;}bool ok=false;const QString text=QInputDialog::getMultiLineText(this,QStringLiteral("Import share links"),QStringLiteral("Paste VLESS, VMess, Trojan, or Shadowsocks links:"),{},&ok);if(!ok||text.trimmed().isEmpty())return;ShareLinkParser parser;const auto results=parser.parseMany(text,pid);int count=0;QStringList errors;for(qsizetype i=0;i<results.size();++i){const auto& x=results.at(i);if(!x.server){errors.append(QStringLiteral("Line %1: %2").arg(i+1).arg(x.error));continue;}if(!profileRepository_->saveServer(*x.server)){errors.append(QStringLiteral("Line %1: %2").arg(i+1).arg(profileRepository_->lastError()));continue;}++count;}refreshProfileServers(pid);QString summary=QStringLiteral("Imported %1 server(s).").arg(count);if(!errors.isEmpty())summary+=QStringLiteral("\n\n")+errors.join(QLatin1Char('\n'));QMessageBox::information(this,QStringLiteral("Import results"),summary);}
void MainWindow::removeSelectedServer(){const QUuid pid=activeProfileId();if(pid.isNull()||!profileRepository_)return;auto* t=profileTables_.value(pid.toString(QUuid::WithoutBraces),nullptr);if(!t||t->currentRow()<0)return;const QUuid id(t->item(t->currentRow(),0)->data(Qt::UserRole).toString());if(!profileRepository_->removeServer(id)){QMessageBox::warning(this,QStringLiteral("Cannot remove Server"),profileRepository_->lastError());return;}refreshProfileServers(pid);}
void MainWindow::addSubscription(){const QUuid pid=activeProfileId();if(pid.isNull()||!profileRepository_){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open a Profile tab first."));return;}QDialog d(this);d.setWindowTitle(QStringLiteral("Add Subscription"));QFormLayout f(&d);QLineEdit name(&d),url(&d);QSpinBox interval(&d);QCheckBox enabled(&d);interval.setRange(5,10080);interval.setValue(360);enabled.setChecked(true);f.addRow(QStringLiteral("Name"),&name);f.addRow(QStringLiteral("HTTP(S) URL"),&url);f.addRow(QStringLiteral("Update interval (minutes)"),&interval);f.addRow(QStringLiteral("Enabled"),&enabled);QDialogButtonBox b(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&d);f.addRow(&b);connect(&b,&QDialogButtonBox::accepted,&d,&QDialog::accept);connect(&b,&QDialogButtonBox::rejected,&d,&QDialog::reject);if(d.exec()!=QDialog::Accepted)return;Subscription x;x.profileId=pid;x.name=name.text();x.url=url.text();x.updateIntervalMinutes=interval.value();x.enabled=enabled.isChecked();if(!profileRepository_->saveSubscription(x)){QMessageBox::warning(this,QStringLiteral("Cannot save Subscription"),profileRepository_->lastError());return;}refreshProfileSubscriptions(pid);}
void MainWindow::removeSelectedSubscription(){const QUuid pid=activeProfileId();if(pid.isNull()||!profileRepository_)return;auto* t=subscriptionTables_.value(pid.toString(QUuid::WithoutBraces),nullptr);if(!t||t->currentRow()<0)return;const QUuid id(t->item(t->currentRow(),0)->data(Qt::UserRole).toString());if(!profileRepository_->removeSubscription(id)){QMessageBox::warning(this,QStringLiteral("Cannot remove Subscription"),profileRepository_->lastError());return;}refreshProfileSubscriptions(pid);}
void MainWindow::refreshSubscriptions(){
    const QUuid pid=activeProfileId();if(pid.isNull()||!profileRepository_||!networkManager_){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open a Profile tab first."));return;}
    const auto list=profileRepository_->subscriptions(pid);int queued=0;
    for(const auto& subscription:list){if(!subscription.enabled)continue;QNetworkRequest request{QUrl(subscription.url)};request.setTransferTimeout(30000);request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::NoLessSafeRedirectPolicy);
        auto* reply=networkManager_->get(request);++queued;
        connect(reply,&QNetworkReply::finished,this,[this,reply,subscription,pid]{
            const QByteArray data=reply->readAll();const auto networkError=reply->error();const QString networkMessage=reply->errorString();reply->deleteLater();
            if(networkError!=QNetworkReply::NoError){statusBar()->showMessage(subscription.name+QStringLiteral(": ")+networkMessage,10000);return;}
            if(data.size()>10*1024*1024){statusBar()->showMessage(subscription.name+QStringLiteral(": response exceeded 10 MiB limit"),10000);return;}
            const QString payload=decodeSubscriptionPayload(data);ShareLinkParser parser;const auto parsed=parser.parseMany(payload,pid);QList<Server> valid;
            for(const auto& item:parsed)if(item.server){Server server=*item.server;const QByteArray stableKey=(subscription.id.toString()+QLatin1Char('|')+server.protocol+QLatin1Char('|')+server.address+QLatin1Char('|')+QString::number(server.port)+QLatin1Char('|')+server.settingsJson).toUtf8();server.id=QUuid::createUuidV5(pid,stableKey);server.subscriptionId=subscription.id;valid.append(server);}
            if(valid.isEmpty()){statusBar()->showMessage(subscription.name+QStringLiteral(": no valid proxy links found; existing servers kept"),12000);return;}
            if(!profileRepository_->replaceSubscriptionServers(subscription.id,pid,valid)){statusBar()->showMessage(subscription.name+QStringLiteral(": ")+profileRepository_->lastError(),12000);return;}
            profileRepository_->markSubscriptionUpdated(subscription.id,QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
            refreshProfileServers(pid);refreshProfileSubscriptions(pid);
            statusBar()->showMessage(subscription.name+QStringLiteral(": imported ")+QString::number(valid.size())+QStringLiteral(" servers"),10000);
        });
    }
    if(queued==0)QMessageBox::information(this,QStringLiteral("No subscriptions"),QStringLiteral("There are no enabled subscriptions in this Profile."));
}
} // namespace coredeck
