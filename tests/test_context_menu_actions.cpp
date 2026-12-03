#include "ui/context_menu_actions.h"

#include <QApplication>
#include <QMenu>
#include <QtTest>

using namespace coredeck;

class InstanceContextMenuActionsTests final : public QObject {
    Q_OBJECT
private slots:
    void stoppedInstanceOffersOnlyValidRuntimeActions(){
        Instance instance;instance.name=QStringLiteral("Stopped");
        QMenu menu;const auto actions=ui::addInstanceContextActions(menu,instance);
        QCOMPARE(menu.actions().size(),11);
        QVERIFY(actions.start->isEnabled());
        QVERIFY(!actions.stop->isEnabled());
        QVERIFY(actions.restart->isEnabled());
        QVERIFY(actions.edit->isEnabled());
        QVERIFY(actions.duplicate->isEnabled());
        QVERIFY(actions.logs->isEnabled());
        QVERIFY(actions.dnsRouting->isEnabled());
        QVERIFY(actions.autoStart->isEnabled());
        QVERIFY(actions.remove->isEnabled());
        QCOMPARE(actions.autoStart->text(),QStringLiteral("Enable Auto-start"));
    }

    void runningInstanceDisablesConflictingAndDestructiveActions(){
        Instance instance;instance.name=QStringLiteral("Running");instance.state=InstanceState::Running;instance.autoStart=true;
        QMenu menu;const auto actions=ui::addInstanceContextActions(menu,instance);
        QVERIFY(!actions.start->isEnabled());
        QVERIFY(actions.stop->isEnabled());
        QVERIFY(actions.restart->isEnabled());
        QVERIFY(!actions.edit->isEnabled());
        QVERIFY(actions.duplicate->isEnabled());
        QVERIFY(actions.logs->isEnabled());
        QVERIFY(actions.dnsRouting->isEnabled());
        QVERIFY(actions.autoStart->isEnabled());
        QVERIFY(!actions.remove->isEnabled());
        QCOMPARE(actions.autoStart->text(),QStringLiteral("Disable Auto-start"));
    }

    void profileContextFactoryProvidesConsistentWorkspaceActions(){
        QMenu menu;const auto actions=ui::addProfileContextActions(menu,true,true);
        QVERIFY(actions.open&&actions.rename&&actions.duplicate&&actions.addServer&&actions.refreshSubscriptions&&actions.testServers&&actions.testTunnels&&actions.remove);
        QCOMPARE(actions.open->text(),QStringLiteral("Open Profile"));
        QCOMPARE(actions.rename->text(),QStringLiteral("Rename Profile…"));
        QCOMPARE(actions.remove->text(),QStringLiteral("Delete Profile"));
        QMenu emptyMenu;const auto empty=ui::addProfileContextActions(emptyMenu,false,false);
        QVERIFY(!empty.testServers->isEnabled());QVERIFY(!empty.testTunnels->isEnabled());QVERIFY(!empty.refreshSubscriptions->isEnabled());
    }

    void serverContextFactoryFiltersChainAndPinnedActions(){
        QMenu normalMenu;const auto normal=ui::addServerContextActions(normalMenu,false,false,true);
        QVERIFY(normal.edit->isEnabled());QVERIFY(normal.toggleEnabled);QVERIFY(normal.pin);QVERIFY(normal.duplicate);
        QVERIFY(!normal.exportChain->isEnabled());QVERIFY(normal.copy&&normal.paste&&normal.testAll);
        QMenu chainMenu;const auto chain=ui::addServerContextActions(chainMenu,true,true,false);
        QCOMPARE(chain.pin->text(),QStringLiteral("Unpin server"));
        QVERIFY(chain.exportChain->isEnabled());QVERIFY(!chain.toggleEnabled);QVERIFY(!chain.duplicate);QVERIFY(chain.remove);
    }

    void subscriptionContextFactoryReflectsEnabledAndInFlightState(){
        Subscription subscription;subscription.enabled=true;
        QMenu activeMenu;const auto active=ui::addSubscriptionContextActions(activeMenu,&subscription,false);
        QVERIFY(active.edit->isEnabled());QCOMPARE(active.toggleEnabled->text(),QStringLiteral("Disable subscription"));QVERIFY(active.refresh->isEnabled());QVERIFY(active.remove->isEnabled());
        QMenu busyMenu;const auto busy=ui::addSubscriptionContextActions(busyMenu,&subscription,true);
        QVERIFY(!busy.edit->isEnabled());QVERIFY(!busy.toggleEnabled->isEnabled());QVERIFY(!busy.refresh->isEnabled());QVERIFY(!busy.remove->isEnabled());
        subscription.enabled=false;
        QMenu disabledMenu;const auto disabled=ui::addSubscriptionContextActions(disabledMenu,&subscription,false);
        QCOMPARE(disabled.toggleEnabled->text(),QStringLiteral("Enable subscription"));QVERIFY(!disabled.refresh->isEnabled());
        QMenu missingMenu;const auto missing=ui::addSubscriptionContextActions(missingMenu,nullptr,false);
        QVERIFY(!missing.edit->isEnabled());QVERIFY(!missing.toggleEnabled->isEnabled());QVERIFY(!missing.refresh->isEnabled());QVERIFY(!missing.remove->isEnabled());
    }

    void transitionalAndFailedStatesUseSameRulesAcrossSurfaces(){
        Instance instance;instance.state=InstanceState::Starting;
        QMenu startingMenu;const auto starting=ui::addInstanceContextActions(startingMenu,instance);
        QVERIFY(!starting.start->isEnabled());QVERIFY(starting.stop->isEnabled());QVERIFY(!starting.edit->isEnabled());QVERIFY(!starting.remove->isEnabled());
        instance.state=InstanceState::Stopping;
        QMenu stoppingMenu;const auto stopping=ui::addInstanceContextActions(stoppingMenu,instance);
        QVERIFY(!stopping.start->isEnabled());QVERIFY(!stopping.stop->isEnabled());QVERIFY(!stopping.restart->isEnabled());QVERIFY(!stopping.edit->isEnabled());QVERIFY(!stopping.remove->isEnabled());
        instance.state=InstanceState::Failed;
        QMenu failedMenu;const auto failed=ui::addInstanceContextActions(failedMenu,instance);
        QVERIFY(failed.start->isEnabled());QVERIFY(!failed.stop->isEnabled());QVERIFY(failed.restart->isEnabled());QVERIFY(failed.edit->isEnabled());QVERIFY(failed.remove->isEnabled());
    }
};

int main(int argc,char** argv){
    qputenv("QT_QPA_PLATFORM","offscreen");
    QApplication application(argc,argv);
    InstanceContextMenuActionsTests tests;
    return QTest::qExec(&tests,argc,argv);
}

#include "test_context_menu_actions.moc"
