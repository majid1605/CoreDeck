#include "core/tor_config_builder.h"
#include "runtime/core_process.h"

#include <QtTest>
#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QProcess>

using namespace coredeck;

class TorConfigBuilderTest final : public QObject {
    Q_OBJECT
private slots:
    void verifiesGeneratedConfigurationWithTorBinaryWhenAvailable() {
        const QString torExecutable = qEnvironmentVariable("COREDECK_TOR_EXECUTABLE");
        if (torExecutable.isEmpty()) QSKIP("Tor binary is not installed in this test environment.");
        QTemporaryDir temporary;
        QVERIFY(temporary.isValid());
        const QString dataDirectory = temporary.filePath(QStringLiteral("tor-data"));
        QVERIFY(QDir().mkpath(dataDirectory));
        const QString torrcPath = temporary.filePath(QStringLiteral("torrc"));
        Instance instance;
        instance.coreType = CoreType::Tor;
        instance.socksPort = 19076;
        instance.httpPort = 19077;
        const auto config = TorConfigBuilder().build(instance, dataDirectory, temporary.filePath(QStringLiteral("control-port")));
        QVERIFY2(config.ok, qPrintable(config.error));
        QFile torrc(torrcPath);
        QVERIFY(torrc.open(QIODevice::WriteOnly | QIODevice::Text));
        const QByteArray torrcBytes = config.torrc.toUtf8();
        QCOMPARE(torrc.write(torrcBytes), static_cast<qint64>(torrcBytes.size()));
        torrc.close();

        QProcess validator;
        validator.setProgram(torExecutable);
        validator.setArguments({QStringLiteral("--verify-config"), QStringLiteral("-f"), torrcPath});
        validator.setWorkingDirectory(QFileInfo(torExecutable).absolutePath());
        validator.setProcessEnvironment(CoreProcess::buildProcessEnvironment(torExecutable));
        validator.start();
        QVERIFY2(validator.waitForStarted(3000), qPrintable(validator.errorString()));
        QVERIFY2(validator.waitForFinished(10000), "Tor --verify-config timed out.");
        const QString output = QString::fromUtf8(validator.readAllStandardError())
            + QString::fromUtf8(validator.readAllStandardOutput());
        QVERIFY2(validator.exitStatus() == QProcess::NormalExit && validator.exitCode() == 0,
            qPrintable(output));
    }

    void buildsIsolatedLoopbackTorConfiguration() {
        Instance instance;
        instance.coreType = CoreType::Tor;
        instance.socksPort = 19050;
        instance.httpPort = 19051;
        const auto result = TorConfigBuilder().build(instance, "/tmp/coredeck/tor-data", "/tmp/coredeck/control-port");
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.torrc.contains("SocksPort 127.0.0.1:19050"));
        QVERIFY(result.torrc.contains("HTTPTunnelPort 127.0.0.1:19051"));
        QVERIFY(result.torrc.contains("ControlPort auto"));
        QVERIFY(result.torrc.contains("CookieAuthentication 1"));
        QVERIFY(result.torrc.contains("DataDirectory"));
        QVERIFY(result.torrc.contains("UseBridges 0"));
        QVERIFY(!result.torrc.contains("SocksPort 0.0.0.0"));
    }

    void writesBridgeAndTransportDirectives() {
        Instance instance;
        instance.coreType = CoreType::Tor;
        instance.socksPort = 19060;
        instance.httpPort = 19061;
        instance.optionsJson = QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("bridges"), QJsonArray{QStringLiteral("obfs4 192.0.2.10:443 FINGERPRINT cert=abc")}}, {QStringLiteral("transportPlugins"), QJsonObject{{QStringLiteral("obfs4"), QCoreApplication::applicationFilePath()}}}}).toJson(QJsonDocument::Compact));
        const auto result = TorConfigBuilder().build(instance, "/tmp/tor-data", "/tmp/control-port");
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.torrc.contains("UseBridges 1"));
        QVERIFY(result.torrc.contains("Bridge obfs4 192.0.2.10:443 FINGERPRINT cert=abc"));
        const QString executable = QDir::fromNativeSeparators(QCoreApplication::applicationFilePath());
        QString normalizedExecutable = executable;
        normalizedExecutable.replace(QLatin1Char('\\'), QLatin1Char('/'));
        QVERIFY(result.torrc.contains(QStringLiteral("ClientTransportPlugin obfs4 exec ") + normalizedExecutable));
        QVERIFY(!result.torrc.contains(QStringLiteral("ClientTransportPlugin obfs4 exec \"")));
        QVERIFY(result.torrc.contains(normalizedExecutable));
    }

    void normalizesWhitespaceInTransportExecutablePaths() {
        QTemporaryDir sourceDirectory(QDir::tempPath() + QStringLiteral("/CoreDeck PT source-XXXXXX"));
        QVERIFY(sourceDirectory.isValid());
#ifdef Q_OS_WIN
        const QString sourcePath = sourceDirectory.filePath(QStringLiteral("lyrebird.exe"));
#else
        const QString sourcePath = sourceDirectory.filePath(QStringLiteral("lyrebird"));
#endif
        QVERIFY(QFile::copy(QCoreApplication::applicationFilePath(), sourcePath));
#ifndef Q_OS_WIN
        QVERIFY(QFile::setPermissions(sourcePath, QFile::permissions(sourcePath)
            | QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther));
#endif
        QString error;
        const QString token = TorConfigBuilder::transportExecutablePathToken(sourcePath, &error);
        QVERIFY2(!token.isEmpty(), qPrintable(error));
        QVERIFY(!token.contains(QRegularExpression(QStringLiteral("\\s"))));
        QVERIFY(!token.contains(QLatin1Char('"')));
        QVERIFY(QFileInfo(token).isFile());
        QVERIFY(QFileInfo(token).isExecutable());

        Instance instance;
        instance.coreType = CoreType::Tor;
        instance.socksPort = 19074;
        instance.httpPort = 19075;
        instance.optionsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("bridges"), QJsonArray{QStringLiteral("obfs4 192.0.2.10:443 FINGERPRINT cert=abc")}},
            {QStringLiteral("transportPlugins"), QJsonObject{{QStringLiteral("lyrebird"), sourcePath}}}
        }).toJson(QJsonDocument::Compact));
        const QString dataDirectory = sourceDirectory.filePath(QStringLiteral("tor data"));
        const auto result = TorConfigBuilder().build(instance, dataDirectory, sourceDirectory.filePath(QStringLiteral("control port")));
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.torrc.contains(QStringLiteral("ClientTransportPlugin obfs4 exec ") + token));
        QVERIFY(!result.torrc.contains(QStringLiteral("ClientTransportPlugin obfs4 exec \"")));
        QString normalizedDataDirectory = dataDirectory;
        normalizedDataDirectory.replace(QLatin1Char('\\'), QLatin1Char('/'));
        QVERIFY(result.torrc.contains(QStringLiteral("DataDirectory \"") + normalizedDataDirectory));
    }

    void honorsEnabledTransportSelection() {
        Instance instance;
        instance.coreType = CoreType::Tor;
        instance.socksPort = 19062;
        instance.httpPort = 19063;
        const QString executable = QCoreApplication::applicationFilePath();
        instance.optionsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("bridges"), QJsonArray{QStringLiteral("obfs4 192.0.2.10:443 FINGERPRINT cert=abc")}},
            {QStringLiteral("enabledTransports"), QJsonArray{QStringLiteral("snowflake")}},
            {QStringLiteral("transportPlugins"), QJsonObject{{QStringLiteral("obfs4"), executable}}}
        }).toJson(QJsonDocument::Compact));
        auto result = TorConfigBuilder().build(instance, "/tmp/tor-data", "/tmp/control-port");
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains("disabled"));

        instance.optionsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("enabledTransports"), QJsonArray{QStringLiteral("snowflake")}},
            {QStringLiteral("transportPlugins"), QJsonObject{{QStringLiteral("obfs4"), executable}}}
        }).toJson(QJsonDocument::Compact));
        result = TorConfigBuilder().build(instance, "/tmp/tor-data", "/tmp/control-port");
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(!result.torrc.contains("ClientTransportPlugin obfs4 exec"));
    }

    void acceptsMeekAzureAliasWhenMeekLiteIsEnabled() {
        Instance instance;
        instance.coreType = CoreType::Tor;
        instance.socksPort = 19064;
        instance.httpPort = 19065;
        const QString executable = QCoreApplication::applicationFilePath();
        instance.optionsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("bridges"), QJsonArray{QStringLiteral("meek-azure 192.0.2.12:443 FINGERPRINT")}},
            {QStringLiteral("enabledTransports"), QJsonArray{QStringLiteral("meek_lite")}},
            {QStringLiteral("transportPlugins"), QJsonObject{{QStringLiteral("meek_lite"), executable}}}
        }).toJson(QJsonDocument::Compact));
        const auto result = TorConfigBuilder().build(instance, "/tmp/tor-data", "/tmp/control-port");
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.torrc.contains("ClientTransportPlugin meek_lite exec"));
    }

    void registersOnlyBridgeTransportsAndKeepsSnowflakeAsItsOwnLyrebirdDirective() {
        Instance instance;
        instance.coreType = CoreType::Tor;
        instance.socksPort = 19066;
        instance.httpPort = 19067;
        const QString lyrebird = QCoreApplication::applicationFilePath();
        instance.optionsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("bridges"), QJsonArray{
                QStringLiteral("obfs4 192.0.2.10:443 FINGERPRINT cert=abc"),
                QStringLiteral("snowflake 192.0.2.3:80 FINGERPRINT url=https://broker.example/ front=front.example"),
                QStringLiteral("webtunnel [2001:db8::1]:443 FINGERPRINT url=https://front.example/secret"),
                QStringLiteral("meek_lite 192.0.2.20:80 FINGERPRINT url=https://meek.example/ front=front.example")
            }},
            {QStringLiteral("enabledTransports"), QJsonArray{
                QStringLiteral("obfs4"), QStringLiteral("snowflake"),
                QStringLiteral("webtunnel"), QStringLiteral("meek_lite")
            }},
            {QStringLiteral("transportPlugins"), QJsonObject{{QStringLiteral("lyrebird"), lyrebird}}}
        }).toJson(QJsonDocument::Compact));
        const auto result = TorConfigBuilder().build(instance, "/tmp/tor-data", "/tmp/control-port");
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.torrc.contains(QStringLiteral(
            "ClientTransportPlugin obfs4,webtunnel,meek_lite exec")));
        QVERIFY(result.torrc.contains(QStringLiteral("ClientTransportPlugin snowflake exec")));
        QVERIFY(!result.torrc.contains(QStringLiteral("obfs4,snowflake")));
        QCOMPARE(result.torrc.count(lyrebird), 2);
        QCOMPARE(result.torrc.count(QStringLiteral("ClientTransportPlugin")), 2);
    }

    void doesNotRegisterEnabledTransportsWithoutMatchingBridges() {
        Instance instance;
        instance.coreType = CoreType::Tor;
        instance.socksPort = 19068;
        instance.httpPort = 19069;
        const QString lyrebird = QCoreApplication::applicationFilePath();
        instance.optionsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("bridges"), QJsonArray{
                QStringLiteral("obfs4 192.0.2.10:443 FINGERPRINT cert=abc")
            }},
            {QStringLiteral("enabledTransports"), QJsonArray{
                QStringLiteral("obfs4"), QStringLiteral("snowflake"),
                QStringLiteral("webtunnel"), QStringLiteral("meek_lite")
            }},
            {QStringLiteral("transportPlugins"), QJsonObject{{QStringLiteral("lyrebird"), lyrebird}}}
        }).toJson(QJsonDocument::Compact));
        const auto result = TorConfigBuilder().build(instance, "/tmp/tor-data", "/tmp/control-port");
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.torrc.contains(QStringLiteral("ClientTransportPlugin obfs4 exec")));
        QVERIFY(!result.torrc.contains(QStringLiteral("snowflake")));
        QVERIFY(!result.torrc.contains(QStringLiteral("webtunnel")));
        QVERIFY(!result.torrc.contains(QStringLiteral("meek_lite")));
        QCOMPARE(result.torrc.count(QStringLiteral("ClientTransportPlugin")), 1);
    }

    void addsRequiredConjureRegistrationArgument() {
        Instance instance;
        instance.coreType = CoreType::Tor;
        instance.socksPort = 19068;
        instance.httpPort = 19069;
        const QString conjure = QCoreApplication::applicationFilePath();
        instance.optionsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("bridges"), QJsonArray{
                QStringLiteral("conjure 192.0.2.3:80 FINGERPRINT url=https://registration.refraction.network/api front=cdn.example")
            }},
            {QStringLiteral("enabledTransports"), QJsonArray{QStringLiteral("conjure")}},
            {QStringLiteral("transportPlugins"), QJsonObject{{QStringLiteral("conjure"), conjure}}}
        }).toJson(QJsonDocument::Compact));
        const auto result = TorConfigBuilder().build(instance, "/tmp/tor-data", "/tmp/control-port");
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.torrc.contains(QStringLiteral("-registerURL https://registration.refraction.network/api")));
    }

    void appliesExitNodeAndStrictNodePolicy() {
        Instance instance;
        instance.coreType = CoreType::Tor;
        instance.socksPort = 19072;
        instance.httpPort = 19073;
        instance.optionsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("exitNodes"), QStringLiteral("{de},{nl}")},
            {QStringLiteral("strictNodes"), true}
        }).toJson(QJsonDocument::Compact));
        auto result = TorConfigBuilder().build(instance, "/tmp/tor-data", "/tmp/control-port");
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.torrc.contains(QStringLiteral("ExitNodes {de},{nl}")));
        QVERIFY(result.torrc.contains(QStringLiteral("StrictNodes 1")));
        instance.optionsJson = QString::fromUtf8(QJsonDocument(QJsonObject{
            {QStringLiteral("exitNodes"), QStringLiteral("{de}")},
            {QStringLiteral("strictNodes"), false}
        }).toJson(QJsonDocument::Compact));
        result = TorConfigBuilder().build(instance, "/tmp/tor-data", "/tmp/control-port");
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.torrc.contains(QStringLiteral("ExitNodes {de}")));
        QVERIFY(!result.torrc.contains(QStringLiteral("StrictNodes")));
    }

    void rejectsMalformedOptionsAndUnsafeBridgeLines() {
        Instance instance;
        instance.coreType = CoreType::Tor;
        instance.socksPort = 19070;
        instance.httpPort = 19071;
        instance.optionsJson = QStringLiteral(R"({"bridges":"not-an-array"})");
        auto result = TorConfigBuilder().build(instance, "/tmp/tor-data", "/tmp/control-port");
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains("array"));

        instance.optionsJson = QStringLiteral(R"({"bridges":["obfs4 192.0.2.1:443\nSocksPort 0.0.0.0:1"]})");
        result = TorConfigBuilder().build(instance, "/tmp/tor-data", "/tmp/control-port");
        QVERIFY(!result.ok);
    }

    void rejectsNonTorInstance() {
        Instance instance;
        instance.coreType = CoreType::Xray;
        const auto result = TorConfigBuilder().build(instance, "/tmp/tor-data", "/tmp/control-port");
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains("Tor Instance"));
    }
};

QTEST_GUILESS_MAIN(TorConfigBuilderTest)
#include "test_tor_config_builder.moc"
