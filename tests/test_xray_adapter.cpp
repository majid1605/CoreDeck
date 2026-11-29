#include "core/xray_adapter.h"
#include <QTest>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QSettings>
#include <QTemporaryDir>
using namespace coredeck;

class XrayAdapterTests final : public QObject {
    Q_OBJECT
private slots:
    void exposesXrayCommandLine() {
        XrayAdapter adapter;
        QCOMPARE(adapter.type(), CoreType::Xray);
        QCOMPARE(adapter.argumentsForConfig(QStringLiteral("/tmp/config.json")),
            QStringList({QStringLiteral("run"), QStringLiteral("-c"), QStringLiteral("/tmp/config.json")}));
    }
    void usesPersistedCustomExecutablePath() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
        QCoreApplication::setOrganizationName(QStringLiteral("CoreDeckTests"));
        QCoreApplication::setApplicationName(QStringLiteral("XrayAdapterTests"));
        qunsetenv("COREDECK_XRAY_PATH");
        const QString executable = directory.filePath(QStringLiteral("custom-xray"));
        QFile file(executable);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("test");
        file.close();
        QSettings settings;
        settings.setValue(QStringLiteral("cores/xrayPath"), executable);
        settings.sync();
        QCOMPARE(XrayAdapter().findExecutable(), QFileInfo(executable).absoluteFilePath());
        settings.clear();
    }
    void usesPortableSiblingCoresDirectory() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString binDirectory = directory.filePath(QStringLiteral("bin"));
        const QString coresDirectory = directory.filePath(QStringLiteral("cores"));
        QVERIFY(QDir().mkpath(binDirectory));
        QVERIFY(QDir().mkpath(coresDirectory));
#ifdef Q_OS_WIN
        const QString executable = QDir(coresDirectory).filePath(QStringLiteral("xray.exe"));
#else
        const QString executable = QDir(coresDirectory).filePath(QStringLiteral("xray"));
#endif
        QFile file(executable);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("portable-test");
        file.close();
        qunsetenv("COREDECK_XRAY_PATH");
        QSettings settings;
        settings.remove(QStringLiteral("cores/xrayPath"));
        settings.sync();
        QCOMPARE(XrayAdapter().findExecutable(binDirectory), QFileInfo(executable).absoluteFilePath());
    }
    void acceptsMinimalOutboundConfiguration() {
        XrayAdapter adapter;
        const QByteArray json = R"({"outbounds":[{"protocol":"freedom","tag":"direct"}]})";
        const auto result = adapter.validateConfig(json);
        QVERIFY2(result.valid, qPrintable(result.error));
    }
    void rejectsMalformedJson() {
        XrayAdapter adapter;
        QVERIFY(!adapter.validateConfig("{").valid);
    }
    void rejectsMissingOutbounds() {
        XrayAdapter adapter;
        QVERIFY(!adapter.validateConfig(R"({"log":{"loglevel":"warning"}})").valid);
    }
    void rejectsEmptyOrMalformedOutboundList() {
        XrayAdapter adapter;
        QVERIFY(!adapter.validateConfig(R"({"outbounds":[]})").valid);
        QVERIFY(!adapter.validateConfig(R"({"outbounds":[{"tag":"direct"}]})").valid);
        QVERIFY(!adapter.validateConfig(R"({"outbounds":["freedom"]})").valid);
    }
};
QTEST_GUILESS_MAIN(XrayAdapterTests)
#include "test_xray_adapter.moc"
