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
