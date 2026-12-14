#include "runtime/tor_process_cleanup.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>

using namespace coredeck;

class TorProcessCleanupTests final : public QObject {
    Q_OBJECT
private slots:
    void terminatesOnlyTheExactManagedExecutable() {
        const QStringList arguments = QCoreApplication::arguments();
        QVERIFY2(arguments.size() >= 2, "Process fixture path was not supplied by CTest.");
        const QString fixture = QFileInfo(arguments.at(1)).absoluteFilePath();
        QVERIFY(QFileInfo(fixture).isExecutable());

        QTemporaryDir otherDirectory;
        QVERIFY(otherDirectory.isValid());
#ifdef Q_OS_WIN
        const QString otherPath = otherDirectory.filePath(QStringLiteral("unrelated.exe"));
#else
        const QString otherPath = otherDirectory.filePath(QStringLiteral("unrelated"));
#endif
        QVERIFY(QFile::copy(fixture, otherPath));
#ifndef Q_OS_WIN
        QVERIFY(QFile::setPermissions(otherPath, QFile::permissions(otherPath)
            | QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther));
#endif

        QProcess managed;
        managed.start(fixture);
        QVERIFY(managed.waitForStarted(3000));
        QProcess unrelated;
        unrelated.start(otherPath);
        QVERIFY(unrelated.waitForStarted(3000));

        const QStringList stopped = TorProcessCleanup::terminateMatchingExecutables({fixture}, 500);
        QVERIFY(!stopped.isEmpty());
        QVERIFY(managed.waitForFinished(3000));
        QCOMPARE(unrelated.state(), QProcess::Running);
        unrelated.terminate();
        if (!unrelated.waitForFinished(1000)) {
            unrelated.kill();
            unrelated.waitForFinished(1000);
        }
    }
};

QTEST_GUILESS_MAIN(TorProcessCleanupTests)
#include "test_tor_process_cleanup.moc"
