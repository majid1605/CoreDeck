#include "core/singbox_config_builder.h"
#include "core/singbox_runtime_info.h"
#include "domain/profile.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QProcess>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using namespace coredeck;

class SingBoxRealCoreValidationTests final : public QObject {
    Q_OBJECT

private:
    static Server server(const QString& protocol, const QString& address,
                         const QString& settings) {
        Server value;
        value.id = QUuid::createUuid();
        value.name = protocol;
        value.profileId = QUuid::createUuid();
        value.protocol = protocol;
        value.address = address;
        value.port = protocol == QStringLiteral("wireguard") ? 51820 : 443;
        value.settingsJson = settings;
        return value;
    }

    static bool validate(const QString& executable, const Server& server,
                         const QString& filePath, QString* diagnostic) {
        Instance instance;
        instance.id = QUuid::createUuid();
        instance.profileId = server.profileId;
        instance.serverId = server.id;
        instance.name = QStringLiteral("Real sing-box validation");
        instance.socksPort = 26080;
        instance.httpPort = 26081;

        const auto built = SingBoxConfigBuilder().build(instance, server);
        if (!built.ok) {
            *diagnostic = QStringLiteral("%1 config generation failed: %2")
                .arg(server.protocol, built.error);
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
        process.start(executable, {QStringLiteral("check"), QStringLiteral("-c"), filePath});
        if (!process.waitForStarted(5000)) {
            *diagnostic = QStringLiteral("Could not start %1: %2").arg(executable, process.errorString());
            return false;
        }
        if (!process.waitForFinished(15000)) {
            process.kill();
            process.waitForFinished(3000);
            *diagnostic = QStringLiteral("%1 check timed out for %2").arg(executable, server.protocol);
            return false;
        }
        if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
            *diagnostic = QStringLiteral("%1 rejected %2 config (exit %3): %4")
                .arg(executable, server.protocol)
                .arg(process.exitCode())
                .arg(QString::fromUtf8(process.readAll()));
            return false;
        }
        return true;
    }

    static QList<Server> commonProtocols() {
        return {
            server(QStringLiteral("vless"), QStringLiteral("vless.example.net"),
                QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls","sni":"cdn.example.net"})")),
            server(QStringLiteral("vmess"), QStringLiteral("vmess.example.net"),
                QStringLiteral(R"({"uuid":"22222222-2222-4222-8222-222222222222","alterId":"0","security":"auto","securityType":"tls","sni":"cdn.example.net"})")),
            server(QStringLiteral("trojan"), QStringLiteral("trojan.example.net"),
                QStringLiteral(R"({"password":"test-password","sni":"cdn.example.net"})")),
            server(QStringLiteral("shadowsocks"), QStringLiteral("ss.example.net"),
                QStringLiteral(R"({"method":"chacha20-ietf-poly1305","password":"test-password"})")),
            server(QStringLiteral("socks"), QStringLiteral("socks.example.net"), QStringLiteral("{}")),
            server(QStringLiteral("hysteria2"), QStringLiteral("hy2.example.net"),
                QStringLiteral(R"({"password":"test-password","sni":"cdn.example.net","obfsType":"salamander","obfsPassword":"test-obfs"})")),
            server(QStringLiteral("tuic"), QStringLiteral("tuic.example.net"),
                QStringLiteral(R"({"uuid":"33333333-3333-4333-8333-333333333333","password":"test-password","congestionControl":"bbr","udpRelayMode":"native"})"))
        };
    }

private slots:
    void validatesCommonProtocolsAgainstBothPinnedReleases() {
        const QString latest = qEnvironmentVariable("COREDECK_SINGBOX_EXECUTABLE");
        const QString compatibility = qEnvironmentVariable("COREDECK_SINGBOX_COMPAT_EXECUTABLE");
        if (latest.isEmpty() || compatibility.isEmpty())
            QSKIP("Set COREDECK_SINGBOX_EXECUTABLE and COREDECK_SINGBOX_COMPAT_EXECUTABLE to run pinned sing-box validation.");

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QList<QPair<QString, QString>> binaries{
            {QStringLiteral("sing-box 1.14.9"), latest},
            {QStringLiteral("sing-box 1.13.0"), compatibility}
        };
        for (const auto& binary : binaries) {
            for (const auto& node : commonProtocols()) {
                QString diagnostic;
                const QString filePath = directory.filePath(
                    binary.first + QLatin1Char('-') + node.protocol + QStringLiteral(".json"));
                QVERIFY2(validate(binary.second, node, filePath, &diagnostic), qPrintable(diagnostic));
            }
        }
    }


    void validatesWarpMasqueUrlTestFailoverAgainstPinnedSingBoxLx() {
        const QString executable = qEnvironmentVariable("COREDECK_SINGBOX_LX_EXECUTABLE");
        const QString privateKey = qEnvironmentVariable("COREDECK_WARP_TEST_PRIVATE_KEY");
        const QString publicKey = qEnvironmentVariable("COREDECK_WARP_TEST_PUBLIC_KEY");
        if (executable.isEmpty() || privateKey.isEmpty() || publicKey.isEmpty())
            QSKIP("Set the pinned sing-box-lx executable and generated WARP test keys to validate MASQUE failover.");

        const SingBoxRuntimeInfo runtime = SingBoxRuntimeInfo::probe(executable);
        QVERIFY2(runtime.valid && runtime.singBoxLx, qPrintable(runtime.error));

        const QJsonObject settings{
            {QStringLiteral("privateKey"), privateKey},
            {QStringLiteral("publicKey"), publicKey},
            {QStringLiteral("ip"), QStringLiteral("172.16.0.2/32")},
            {QStringLiteral("ipv6"), QStringLiteral("2606:4700:110::2/128")},
            {QStringLiteral("vhttp"), QStringLiteral("auto")},
            {QStringLiteral("sni"), QStringLiteral("www.cloudflare.com")},
            {QStringLiteral("uri"), QStringLiteral("https://cloudflareaccess.com")},
            {QStringLiteral("mtu"), 1280}
        };
        const Server warp = server(QStringLiteral("masque"), QStringLiteral("162.159.198.55"),
            QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact)));
        Instance instance;
        instance.id = QUuid::createUuid();
        instance.profileId = warp.profileId;
        instance.serverId = warp.id;
        instance.name = QStringLiteral("Real sing-box-lx WARP failover validation");
        instance.socksPort = 26280;
        instance.httpPort = 26281;

        QTemporaryDir settingsDirectory;
        QVERIFY(settingsDirectory.isValid());
        QCoreApplication::setOrganizationName(QStringLiteral("CoreDeckIntegrationTests"));
        QCoreApplication::setApplicationName(QStringLiteral("WarpMasqueValidation"));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory.path());
        QSettings preferences;
        const QString useLxKey = QStringLiteral("cores/useSingBoxLx");
        const bool hadUseLx = preferences.contains(useLxKey);
        const QVariant previousUseLx = preferences.value(useLxKey);
        preferences.setValue(useLxKey, true);
        preferences.sync();

        const auto built = SingBoxConfigBuilder([runtime] { return runtime; }).build(instance, warp);
        if (hadUseLx) preferences.setValue(useLxKey, previousUseLx); else preferences.remove(useLxKey);
        preferences.sync();
        QVERIFY2(built.ok, qPrintable(built.error));
        QJsonObject config = built.document.object();
        const QJsonArray originalOutbounds = config.value(QStringLiteral("outbounds")).toArray();
        QJsonObject masque;
        QJsonArray outbounds;
        for (const QJsonValue& value : originalOutbounds) {
            const QJsonObject outbound = value.toObject();
            if (outbound.value(QStringLiteral("type")).toString() == QStringLiteral("masque"))
                masque = outbound;
            else
                outbounds.append(outbound);
        }
        QVERIFY(!masque.isEmpty());
        const QJsonObject route = config.value(QStringLiteral("route")).toObject();
        QCOMPARE(route.value(QStringLiteral("default_domain_resolver")).toString(),
            config.value(QStringLiteral("dns")).toObject().value(QStringLiteral("final")).toString());

        QJsonObject first = masque;
        first.insert(QStringLiteral("tag"), QStringLiteral("proxy-candidate-0"));
        first.insert(QStringLiteral("server"), QStringLiteral("162.159.198.55"));
        QJsonObject second = masque;
        second.insert(QStringLiteral("tag"), QStringLiteral("proxy-candidate-1"));
        second.insert(QStringLiteral("server"), QStringLiteral("162.159.198.56"));
        outbounds.prepend(second);
        outbounds.prepend(first);
        outbounds.append(QJsonObject{
            {QStringLiteral("type"), QStringLiteral("urltest")},
            {QStringLiteral("tag"), QStringLiteral("proxy")},
            {QStringLiteral("outbounds"), QJsonArray{QStringLiteral("proxy-candidate-0"), QStringLiteral("proxy-candidate-1")}},
            {QStringLiteral("url"), QStringLiteral("https://www.gstatic.com/generate_204")},
            {QStringLiteral("interval"), QStringLiteral("30s")},
            {QStringLiteral("tolerance"), 50},
            {QStringLiteral("idle_timeout"), QStringLiteral("5m")},
            {QStringLiteral("interrupt_exist_connections"), true}
        });
        config.insert(QStringLiteral("outbounds"), outbounds);

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString filePath = directory.filePath(QStringLiteral("warp-masque-urltest.json"));
        QFile file(filePath);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        const QByteArray json = QJsonDocument(config).toJson(QJsonDocument::Indented);
        QCOMPARE(file.write(json), static_cast<qint64>(json.size()));
        file.close();

        QProcess process;
        process.setProcessChannelMode(QProcess::MergedChannels);
        process.start(executable, {QStringLiteral("check"), QStringLiteral("-c"), filePath});
        QVERIFY2(process.waitForStarted(5000), qPrintable(process.errorString()));
        QVERIFY2(process.waitForFinished(15000), "sing-box-lx MASQUE failover config validation timed out.");
        const QByteArray output = process.readAll();
        QVERIFY2(process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0,
            qPrintable(QStringLiteral("sing-box-lx rejected MASQUE URLTest failover config: %1")
                .arg(QString::fromUtf8(output))));
    }

    void validatesExtendedProtocolsAndOrderedChainAgainstLatestRelease() {
        const QString executable = qEnvironmentVariable("COREDECK_SINGBOX_EXECUTABLE");
        if (executable.isEmpty())
            QSKIP("Set COREDECK_SINGBOX_EXECUTABLE to run pinned sing-box validation.");

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QList<Server> extended{
            server(QStringLiteral("shadowtls"), QStringLiteral("shadowtls.example.net"),
                QStringLiteral(R"({"version":3,"password":"test-password","sni":"cdn.example.net"})")),
            server(QStringLiteral("ssh"), QStringLiteral("ssh.example.net"),
                QStringLiteral(R"({"username":"test-user","password":"test-password"})")),
            server(QStringLiteral("anytls"), QStringLiteral("anytls.example.net"),
                QStringLiteral(R"({"password":"test-password","sni":"cdn.example.net","idleCheck":"30s","idleTimeout":"30s","minIdle":"1"})")),
            server(QStringLiteral("naive"), QStringLiteral("naive.example.net"),
                QStringLiteral(R"({"username":"test-user","password":"test-password","sni":"cdn.example.net"})")),
            server(QStringLiteral("wireguard"), QStringLiteral("wg.example.net"),
                QStringLiteral(R"({"privateKey":"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=","peerPublicKey":"BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB=","localAddress":"10.0.0.2/32","allowedIPs":"0.0.0.0/0"})"))
        };
        for (const auto& node : extended) {
            QString diagnostic;
            const QString filePath = directory.filePath(node.protocol + QStringLiteral(".json"));
            QVERIFY2(validate(executable, node, filePath, &diagnostic), qPrintable(diagnostic));
        }

        Instance instance;
        instance.id = QUuid::createUuid();
        instance.name = QStringLiteral("Real sing-box chain validation");
        instance.socksPort = 26180;
        instance.httpPort = 26181;
        const Server entry = commonProtocols().at(5);
        const Server exit = extended.at(2);
        const auto chain = SingBoxConfigBuilder().build(instance, QList<Server>{entry, exit});
        QVERIFY2(chain.ok, qPrintable(chain.error));
        const QString chainPath = directory.filePath(QStringLiteral("ordered-chain.json"));
        QFile file(chainPath);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        const QByteArray json = chain.document.toJson(QJsonDocument::Indented);
        QCOMPARE(file.write(json), static_cast<qint64>(json.size()));
        file.close();

        QProcess process;
        process.setProcessChannelMode(QProcess::MergedChannels);
        process.start(executable, {QStringLiteral("check"), QStringLiteral("-c"), chainPath});
        QVERIFY2(process.waitForStarted(5000), qPrintable(process.errorString()));
        QVERIFY2(process.waitForFinished(15000), "sing-box chain config validation timed out.");
        const QByteArray output = process.readAll();
        QVERIFY2(process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0,
                 qPrintable(QStringLiteral("sing-box rejected ordered chain: %1").arg(QString::fromUtf8(output))));
    }
};

QTEST_GUILESS_MAIN(SingBoxRealCoreValidationTests)
#include "test_singbox_real_core_validation.moc"
