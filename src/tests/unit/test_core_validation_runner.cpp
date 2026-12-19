#include "core/core_validation_runner.h"

#include <QFile>
#include <QFileDevice>
#include <QTemporaryDir>
#include <QtTest>

using namespace coredeck;

class CoreValidationRunnerTests final : public QObject {
    Q_OBJECT

private slots:
    void validatesThroughSelectedExecutableAndCapturesDiagnostics()
    {
#ifdef Q_OS_WIN
        QSKIP("Shell-script Core validator fixture is Unix-only.");
#else
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString executable = directory.filePath(QStringLiteral("fake-sing-box"));
        QFile script(executable);
        QVERIFY(script.open(QIODevice::WriteOnly | QIODevice::Text));
        const QByteArray source = QByteArrayLiteral(
            "#!/bin/sh\n"
            "if [ \"$1\" != \"check\" ] || [ \"$2\" != \"-c\" ]; then echo \"wrong arguments\"; exit 9; fi\n"
            "test -s \"$3\" || exit 8\n"
            "echo \"native validation accepted\"\n"
            "exit 0\n");
        QCOMPARE(script.write(source), source.size());
        script.close();
        QVERIFY(QFile::setPermissions(executable,
            QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));

        const CoreValidationResult result = CoreValidationRunner::validate(
            CoreType::SingBox, executable, QByteArrayLiteral("{\"outbounds\":[]}"));
        QVERIFY2(result.valid, qPrintable(result.error));
        QVERIFY(result.output.contains(QStringLiteral("native validation accepted")));
#endif
    }

    void returnsNativeCoreRejectionOutput()
    {
#ifdef Q_OS_WIN
        QSKIP("Shell-script Core validator fixture is Unix-only.");
#else
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString executable = directory.filePath(QStringLiteral("rejecting-xray"));
        QFile script(executable);
        QVERIFY(script.open(QIODevice::WriteOnly | QIODevice::Text));
        const QByteArray source = QByteArrayLiteral(
            "#!/bin/sh\n"
            "echo \"invalid inbound protocol\"\n"
            "exit 23\n");
        QCOMPARE(script.write(source), source.size());
        script.close();
        QVERIFY(QFile::setPermissions(executable,
            QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));

        const CoreValidationResult result = CoreValidationRunner::validate(
            CoreType::Xray, executable, QByteArrayLiteral("{}"));
        QVERIFY(!result.valid);
        QCOMPARE(result.exitCode, 23);
        QVERIFY(result.error.contains(QStringLiteral("invalid inbound protocol")));
#endif
    }

    void refusesMissingExecutable()
    {
        const CoreValidationResult result = CoreValidationRunner::validate(
            CoreType::SingBox, QStringLiteral("/no/such/coredeck-core"), QByteArrayLiteral("{}"));
        QVERIFY(!result.valid);
        QVERIFY(result.error.contains(QStringLiteral("does not exist")));
    }
};

QTEST_GUILESS_MAIN(CoreValidationRunnerTests)
#include "test_core_validation_runner.moc"
