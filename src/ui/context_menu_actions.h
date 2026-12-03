#pragma once

#include "application/instance_actions.h"
#include "domain/profile.h"
#include <QAction>
#include <QMenu>
#include <QStyle>

namespace coredeck::ui {

struct InstanceContextActions {
    QAction* start{nullptr};
    QAction* stop{nullptr};
    QAction* restart{nullptr};
    QAction* edit{nullptr};
    QAction* duplicate{nullptr};
    QAction* logs{nullptr};
    QAction* dnsRouting{nullptr};
    QAction* autoStart{nullptr};
    QAction* remove{nullptr};
};

inline InstanceContextActions addInstanceContextActions(QMenu& menu,const Instance& instance){
    InstanceContextActions actions;
    actions.start=menu.addAction(menu.style()->standardIcon(QStyle::SP_MediaPlay),QStringLiteral("Start"));
    actions.stop=menu.addAction(menu.style()->standardIcon(QStyle::SP_MediaStop),QStringLiteral("Stop"));
    actions.restart=menu.addAction(menu.style()->standardIcon(QStyle::SP_BrowserReload),QStringLiteral("Restart"));
    menu.addSeparator();
    actions.edit=menu.addAction(QStringLiteral("Edit Instance…"));
    actions.duplicate=menu.addAction(QStringLiteral("Duplicate Instance"));
    actions.logs=menu.addAction(QStringLiteral("View Logs"));
    actions.dnsRouting=menu.addAction(QStringLiteral("DNS && Routing…"));
    actions.autoStart=menu.addAction(instance.autoStart?QStringLiteral("Disable Auto-start"):QStringLiteral("Enable Auto-start"));
    menu.addSeparator();
    actions.remove=menu.addAction(menu.style()->standardIcon(QStyle::SP_TrashIcon),QStringLiteral("Remove Instance"));
    actions.start->setEnabled(instanceActions::canStart(instance.state));
    actions.stop->setEnabled(instanceActions::canStop(instance.state));
    actions.restart->setEnabled(instanceActions::canRestart(instance.state));
    const bool inactive=instance.state==InstanceState::Stopped||instance.state==InstanceState::Failed;
    actions.edit->setEnabled(inactive);
    actions.remove->setEnabled(inactive);
    return actions;
}


struct ProfileContextActions {
    QAction* open{nullptr};QAction* rename{nullptr};QAction* duplicate{nullptr};
    QAction* addServer{nullptr};QAction* refreshSubscriptions{nullptr};
    QAction* testServers{nullptr};QAction* testTunnels{nullptr};QAction* remove{nullptr};
};
inline ProfileContextActions addProfileContextActions(QMenu& menu,bool hasServers,bool hasEnabledSubscriptions){
    ProfileContextActions actions;
    actions.open=menu.addAction(QStringLiteral("Open Profile"));
    actions.rename=menu.addAction(QStringLiteral("Rename Profile…"));
    actions.duplicate=menu.addAction(QStringLiteral("Duplicate Profile"));
    menu.addSeparator();
    actions.addServer=menu.addAction(QStringLiteral("Add Server…"));
    actions.refreshSubscriptions=menu.addAction(QStringLiteral("Refresh Subscriptions"));
    menu.addSeparator();
    actions.testServers=menu.addAction(QStringLiteral("Test all servers"));
    actions.testTunnels=menu.addAction(QStringLiteral("Test all server tunnels"));
    actions.testServers->setEnabled(hasServers);actions.testTunnels->setEnabled(hasServers);
    actions.refreshSubscriptions->setEnabled(hasEnabledSubscriptions);
    menu.addSeparator();
    actions.remove=menu.addAction(menu.style()->standardIcon(QStyle::SP_TrashIcon),QStringLiteral("Delete Profile"));
    return actions;
}

struct ServerContextActions {
    QAction* edit{nullptr};QAction* toggleEnabled{nullptr};QAction* pin{nullptr};
    QAction* duplicate{nullptr};QAction* assign{nullptr};QAction* test{nullptr};
    QAction* moveUp{nullptr};QAction* moveDown{nullptr};QAction* remove{nullptr};
    QAction* exportChain{nullptr};QAction* copy{nullptr};QAction* paste{nullptr};QAction* testAll{nullptr};
};
inline ServerContextActions addServerContextActions(QMenu& menu,bool pinned,bool isChain,bool includeBulkActions){
    ServerContextActions actions;
    actions.edit=menu.addAction(menu.style()->standardIcon(QStyle::SP_FileDialogDetailedView),QStringLiteral("Edit server…"));
    if(includeBulkActions){
        actions.toggleEnabled=menu.addAction(QStringLiteral("Enable / Disable"));
        actions.pin=menu.addAction(pinned?QStringLiteral("Unpin server"):QStringLiteral("Pin server to top"));
        actions.duplicate=menu.addAction(QStringLiteral("Duplicate server"));
        actions.assign=menu.addAction(QStringLiteral("Assign to Profile Instance"));
        actions.test=menu.addAction(menu.style()->standardIcon(QStyle::SP_ArrowRight),QStringLiteral("Test TCP latency"));
        actions.moveUp=menu.addAction(QStringLiteral("Move up"));
        actions.moveDown=menu.addAction(QStringLiteral("Move down"));
    }else{
        actions.pin=menu.addAction(pinned?QStringLiteral("Unpin server"):QStringLiteral("Pin server to top"));
    }
    actions.exportChain=menu.addAction(QStringLiteral("Export Proxy Chain Archive…"));
    actions.exportChain->setEnabled(isChain);
    if(includeBulkActions){
        actions.remove=menu.addAction(menu.style()->standardIcon(QStyle::SP_TrashIcon),QStringLiteral("Remove selected server(s)"));
        menu.addSeparator();
        actions.copy=menu.addAction(QStringLiteral("Copy selected server(s)"));
        actions.paste=menu.addAction(QStringLiteral("Paste server(s)"));
        menu.addSeparator();
        actions.testAll=menu.addAction(QStringLiteral("Test all servers in this Profile"));
    }else{
        actions.remove=menu.addAction(menu.style()->standardIcon(QStyle::SP_TrashIcon),QStringLiteral("Remove server"));
    }
    return actions;
}

struct SubscriptionContextActions {
    QAction* edit{nullptr};QAction* toggleEnabled{nullptr};QAction* refresh{nullptr};QAction* remove{nullptr};
};
inline SubscriptionContextActions addSubscriptionContextActions(QMenu& menu,const Subscription* subscription,bool inFlight){
    SubscriptionContextActions actions;
    actions.edit=menu.addAction(QStringLiteral("Edit subscription…"));
    actions.toggleEnabled=menu.addAction(subscription&&subscription->enabled?QStringLiteral("Disable subscription"):QStringLiteral("Enable subscription"));
    actions.refresh=menu.addAction(QStringLiteral("Refresh subscription"));
    actions.remove=menu.addAction(menu.style()->standardIcon(QStyle::SP_TrashIcon),QStringLiteral("Remove subscription"));
    const bool exists=subscription!=nullptr;
    actions.edit->setEnabled(exists&&!inFlight);actions.toggleEnabled->setEnabled(exists&&!inFlight);
    actions.refresh->setEnabled(exists&&subscription->enabled&&!inFlight);
    actions.remove->setEnabled(exists&&!inFlight);
    return actions;
}

} // namespace coredeck::ui
