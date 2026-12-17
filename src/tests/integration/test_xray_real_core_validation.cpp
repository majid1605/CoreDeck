#include "core/xray_config_builder.h"
#include "domain/profile.h"

#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>

using namespace coredeck;

class XrayRealCoreValidationTests final : public QObject {
    Q_OBJECT

private:
    static Server server(const QString& protocol, const QString& name,
                         const QString& settings) {
        Server value;
        value.id = QUuid::createUuid();
        value.profileId = QUuid::createUuid();
        value.name = name;
        value.protocol = protocol;
        value.address = name + QStringLiteral(".example.net");
        value.port = 443;
        value.settingsJson = settings;
        return value;
    }

    static bool validate(const QString& executable, const Server& node,
                         const QString& filePath, QString* diagnostic) {
        Instance instance;
        instance.id = QUuid::createUuid();
        instance.name = QStringLiteral("Real Xray config validation");
        instance.profileId = node.profileId;
        instance.serverId = node.id;
        instance.socksPort = 27080;
        instance.httpPort = 27081;

        const auto built = XrayConfigBuilder().build(instance, node);
        if (!built.ok) {
            *diagnostic = QStringLiteral("%1 config generation failed: %2")
                .arg(node.protocol, built.error);
            return false;
        }

        QFile file(filePath);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            *diagnostic = QStringLiteral("Cannot write config fixture: %1").arg(file.errorString());
            return false;
        }
        const QByteArray json = built.document.toJson(QJsonDocument::Indented);
        if (file.write(json) != json.size()) {
            *diagnostic = QStringLiteral("Cannot write complete config fixture: %1").arg(file.errorString());
            return false;
        }
        file.close();

        QProcess process;
        process.setProcessChannelMode(QProcess::MergedChannels);
        process.start(executable, {QStringLiteral("run"), QStringLiteral("-test"),
                                   QStringLiteral("-c"), filePath});
        if (!process.waitForStarted(5000)) {
            *diagnostic = QStringLiteral("Could not start %1: %2").arg(executable, process.errorString());
            return false;
        }
        if (!process.waitForFinished(15000)) {
            process.kill();
            process.waitForFinished(3000);
            *diagnostic = QStringLiteral("Xray config validation timed out for %1").arg(node.protocol);
            return false;
        }
        if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
            *diagnostic = QStringLiteral("Pinned Xray rejected %1 config (exit %2): %3")
                .arg(node.protocol)
                .arg(process.exitCode())
                .arg(QString::fromUtf8(process.readAll()));
            return false;
        }
        return true;
    }

private slots:
    void validatesGeneratedProtocolsAndModernTransportsAgainstPinnedXray() {
        const QString executable = qEnvironmentVariable("COREDECK_XRAY_EXECUTABLE");
        if (executable.isEmpty())
            QSKIP("Set COREDECK_XRAY_EXECUTABLE to run pinned Xray config validation.");

        const QList<Server> nodes{
            server(QStringLiteral("vless"), QStringLiteral("vless-tls"),
                QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","security":"tls","sni":"cdn.example.net"})")),
            server(QStringLiteral("vless"), QStringLiteral("vless-reality-vision"),
                QStringLiteral(R"({"uuid":"22222222-2222-4222-8222-222222222222","flow":"xtls-rprx-vision","security":"reality","sni":"www.example.net","pbk":"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA","sid":"01234567","fp":"chrome"})")),
            server(QStringLiteral("vless"), QStringLiteral("vless-xhttp"),
                QStringLiteral(R"({"uuid":"33333333-3333-4333-8333-333333333333","securityType":"tls","sni":"cdn.example.net","transport":"xhttp","path":"/edge","xhttpMode":"auto","host":"cdn.example.net"})")),
            server(QStringLiteral("vless"), QStringLiteral("vless-websocket"),
                QStringLiteral(R"({"uuid":"44444444-4444-4444-8444-444444444444","securityType":"tls","sni":"cdn.example.net","transport":"ws","wsPath":"/edge","wsHost":"cdn.example.net"})")),
            server(QStringLiteral("vmess"), QStringLiteral("vmess-grpc"),
                QStringLiteral(R"({"uuid":"55555555-5555-4555-8555-555555555555","alterId":"0","security":"auto","securityType":"tls","sni":"cdn.example.net","transport":"grpc","serviceName":"edge"})")),
            server(QStringLiteral("trojan"), QStringLiteral("trojan-tls"),
                QStringLiteral(R"({"password":"test-password","sni":"cdn.example.net"})")),
            server(QStringLiteral("shadowsocks"), QStringLiteral("shadowsocks"),
                QStringLiteral(R"({"method":"aes-128-gcm","password":"test-password"})")),
            server(QStringLiteral("socks"), QStringLiteral("socks"),
                QStringLiteral(R"({"user":"test-user","password":"test-password"})")),
            server(QStringLiteral("http"), QStringLiteral("http"),
                QStringLiteral(R"({"user":"test-user","password":"test-password"})"))
        };

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        for (qsizetype i = 0; i < nodes.size(); ++i) {
            QString diagnostic;
            const QString filePath = directory.filePath(
                QStringLiteral("xray-%1-%2.json").arg(i).arg(nodes.at(i).name));
            QVERIFY2(validate(executable, nodes.at(i), filePath, &diagnostic), qPrintable(diagnostic));
        }
    }
};

QTEST_GUILESS_MAIN(XrayRealCoreValidationTests)
#include "test_xray_real_core_validation.moc"
