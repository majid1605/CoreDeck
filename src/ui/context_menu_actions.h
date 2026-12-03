#pragma once

#include "application/instance_actions.h"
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

} // namespace coredeck::ui
