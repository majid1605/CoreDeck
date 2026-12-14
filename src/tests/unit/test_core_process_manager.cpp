#include "runtime/core_process_manager.h"
#include <QTest>
#include <QSignalSpy>
#include <QDir>
#include <QTemporaryDir>
#include <QStringList>

using namespace coredeck;

namespace {
QString missingExecutablePath() {
    const QString suffix =
#ifdef Q_OS_WIN
        QStringLiteral(".exe");
#else
        QString();
#endif
    // Use a unique path under the platform temp directory instead of a fixed
    // drive/root path. Windows runners may have arbitrary drive mappings.
    return QDir::temp().filePath(
        QStringLiteral("CoreDeck-missing-%1/xray%2")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces), suffix));
}
}

class CoreProcessManagerTests final : public QObject {
    Q_OBJECT
private slots:
    void runtimeEnvironmentIncludesBundleAndTransportDirectories() {
        QTemporaryDir bundle;
        QVERIFY(bundle.isValid());
        QVERIFY(QDir().mkpath(bundle.filePath(QStringLiteral("pluggable_transports"))));
        QVERIFY(QDir().mkpath(bundle.filePath(QStringLiteral("lib"))));
        const auto environment = CoreProcess::buildProcessEnvironment(bundle.filePath(QStringLiteral("tor")));
#ifdef Q_OS_WIN
        const QStringList paths = environment.value(QStringLiteral("PATH")).split(QDir::listSeparator());
        QVERIFY(paths.contains(bundle.path()));
        QVERIFY(paths.contains(bundle.filePath(QStringLiteral("pluggable_transports"))));
#else
        const QStringList paths = environment.value(QStringLiteral("LD_LIBRARY_PATH")).split(QLatin1Char(':'));
        QVERIFY(paths.contains(bundle.path()));
        QVERIFY(paths.contains(bundle.filePath(QStringLiteral("pluggable_transports"))));
        QVERIFY(paths.contains(bundle.filePath(QStringLiteral("lib"))));
#endif
    }

    void rejectsNullInstanceIdentity() {
        CoreProcessManager manager;
        QVERIFY(manager.start({}, QStringLiteral("xray"), {}) == nullptr);
        QCOMPARE(manager.count(), 0);
    }

    void tracksIndependentInstanceProcesses() {
        CoreProcessManager manager;
        const QString missing = missingExecutablePath();
        const QUuid first = QUuid::createUuid();
        const QUuid second = QUuid::createUuid();
        auto* one = manager.start(first, missing, {});
        auto* two = manager.start(second, missing, {});
        QVERIFY(one);
        QVERIFY(two);
        QVERIFY(one != two);
        QCOMPARE(manager.count(), 2);
        QTRY_COMPARE_WITH_TIMEOUT(one->state(), InstanceState::Failed, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(two->state(), InstanceState::Failed, 5000);
    }

    void failedStartEmitsTerminalLifecycleSignal() {
        const QString missing = missingExecutablePath();
        CoreProcessManager manager;
        const QUuid id = QUuid::createUuid();
        auto* process = manager.start(id, missing, {});
        QVERIFY(process);
        QSignalSpy finishedSpy(process, &CoreProcess::finished);
        QVERIFY(finishedSpy.isValid());
        QTRY_COMPARE_WITH_TIMEOUT(process->state(), InstanceState::Failed, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
        const auto arguments = finishedSpy.takeFirst();
        QCOMPARE(arguments.at(0).toInt(), -1);
        QCOMPARE(arguments.at(1).value<QProcess::ExitStatus>(), QProcess::CrashExit);
    }

    void rejectsDuplicateLiveStartRequest() {
        const QString missing = missingExecutablePath();
        CoreProcessManager manager;
        const QUuid id = QUuid::createUuid();
        auto* first = manager.start(id, missing, {});
        QVERIFY(first);
        QTRY_COMPARE_WITH_TIMEOUT(first->state(), InstanceState::Failed, 5000);
        auto* second = manager.start(id, missing, {});
        QVERIFY(second);
        QVERIFY(second != first);
    }

    void removesStoppedProcessAndReleasesInstanceEntry() {
        const QString fixture = qEnvironmentVariable("COREDECK_PROCESS_FIXTURE");
        QVERIFY2(!fixture.isEmpty(), "Process fixture path was not provided by CTest.");
        CoreProcessManager manager;
        const QUuid id = QUuid::createUuid();
        auto* process = manager.start(id, fixture, {});
        QVERIFY(process);
        QTRY_COMPARE_WITH_TIMEOUT(process->state(), InstanceState::Running, 5000);
        QVERIFY(manager.stop(id, 100));
        QTRY_COMPARE_WITH_TIMEOUT(process->state(), InstanceState::Stopped, 5000);
        QVERIFY(manager.remove(id));
        QCOMPARE(manager.count(), 0);
        QVERIFY(manager.find(id) == nullptr);
    }

    void refusesToRemoveLiveProcess() {
        const QString fixture = qEnvironmentVariable("COREDECK_PROCESS_FIXTURE");
        QVERIFY2(!fixture.isEmpty(), "Process fixture path was not provided by CTest.");
        CoreProcessManager manager;
        const QUuid id = QUuid::createUuid();
        auto* process = manager.start(id, fixture, {});
        QVERIFY(process);
        QTRY_COMPARE_WITH_TIMEOUT(process->state(), InstanceState::Running, 5000);
        QVERIFY(!manager.remove(id));
        QCOMPARE(manager.count(), 1);
        QVERIFY(manager.stop(id, 100));
        QTRY_COMPARE_WITH_TIMEOUT(process->state(), InstanceState::Stopped, 5000);
        QVERIFY(manager.remove(id));
        QCOMPARE(manager.count(), 0);
    }

    void userStopIsNotReportedAsCrash() {
        const QString fixture = qEnvironmentVariable("COREDECK_PROCESS_FIXTURE");
        QVERIFY2(!fixture.isEmpty(), "Process fixture path was not provided by CTest.");
        CoreProcessManager manager;
        const QUuid id = QUuid::createUuid();
        auto* process = manager.start(id, fixture, {});
        QVERIFY(process);
        QTRY_COMPARE_WITH_TIMEOUT(process->state(), InstanceState::Running, 5000);
        QVERIFY(manager.stop(id, 100));
        QTRY_COMPARE_WITH_TIMEOUT(process->state(), InstanceState::Stopped, 5000);
    }
};

QTEST_GUILESS_MAIN(CoreProcessManagerTests)
#include "test_core_process_manager.moc"
