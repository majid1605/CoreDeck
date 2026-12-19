#include "core/wireguard_config_importer.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <QtTest>

using namespace coredeck;

class WireGuardConfigImporterTests final : public QObject {
    Q_OBJECT
private:
    static QString key()
    {
        return QStringLiteral("AQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQE=");
    }

    static QString config(const QString& peerBlocks = QStringLiteral(
        "[Peer]\nPublicKey = AQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQE=\n"
        "Endpoint = vpn.example.net:51820\nAllowedIPs = 0.0.0.0/0, ::/0\n"
        "PersistentKeepalive = 25\n"))
    {
        return QStringLiteral(
            "[Interface]\nPrivateKey = AQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQE=\n"
            "Address = 10.0.0.2/32, fd00::2/128\nDNS = 1.1.1.1, 2606:4700:4700::1111\n"
            "MTU = 1420\n") + peerBlocks;
    }

private slots:
    void importsStandardWireGuardAndReportsUnsupportedDnsPolicy()
    {
        const auto result = WireGuardConfigImporter::parse(config(), QStringLiteral("wg-home.conf"), {});
        QVERIFY2(result.ok(), qPrintable(result.error));
        QCOMPARE(result.servers.size(), 1);
        const Server& server = result.servers.first();
        QCOMPARE(server.protocol, QStringLiteral("wireguard"));
        QCOMPARE(server.name, QStringLiteral("wg-home.conf"));
        QCOMPARE(server.address, QStringLiteral("vpn.example.net"));
        QCOMPARE(server.port, quint16(51820));
        const QJsonObject settings = QJsonDocument::fromJson(server.settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("privateKey")).toString(), key());
        QCOMPARE(settings.value(QStringLiteral("peerPublicKey")).toString(), key());
        QCOMPARE(settings.value(QStringLiteral("localAddress")).toString(), QStringLiteral("10.0.0.2/32, fd00::2/128"));
        QCOMPARE(settings.value(QStringLiteral("allowedIPs")).toString(), QStringLiteral("0.0.0.0/0, ::/0"));
        QCOMPARE(settings.value(QStringLiteral("keepalive")).toString(), QStringLiteral("25"));
        QCOMPARE(settings.value(QStringLiteral("mtu")).toString(), QStringLiteral("1420"));
        QVERIFY(!settings.contains(QStringLiteral("awgVersion")));
        QVERIFY(std::any_of(result.warnings.cbegin(), result.warnings.cend(),
            [](const QString& warning) { return warning.contains(QStringLiteral("DNS")); }));
    }

    void importsMultiplePeersAndIpv6Endpoints()
    {
        const QString peers =
            "[Peer]\nPublicKey = AQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQE=\n"
            "Endpoint = vpn-one.example.net:51820\nAllowedIPs = 10.0.0.0/8\n"
            "[Peer]\nPublicKey = AQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQE=\n"
            "Endpoint = [2001:db8::1]:443\nAllowedIPs = ::/0\n";
        const auto result = WireGuardConfigImporter::parse(config(peers), QStringLiteral("multi.conf"), {});
        QVERIFY2(result.ok(), qPrintable(result.error));
        QCOMPARE(result.servers.size(), 2);
        QCOMPARE(result.servers.at(0).name, QStringLiteral("multi.conf — Peer 1"));
        QCOMPARE(result.servers.at(1).name, QStringLiteral("multi.conf — Peer 2"));
        QCOMPARE(result.servers.at(1).address, QStringLiteral("2001:db8::1"));
        QCOMPARE(result.servers.at(1).port, quint16(443));
    }

    void requiresExplicitAmneziaGenerationAndMapsV2Fields()
    {
        const QString awg = config().replace(QStringLiteral("MTU = 1420"),
            QStringLiteral("MTU = 1420\nJc = 5\nJmin = 10\nJmax = 20\nS1 = 30"));
        const auto missingVersion = WireGuardConfigImporter::parse(awg, QStringLiteral("awg.conf"), {});
        QVERIFY(!missingVersion.ok());
        QVERIFY(missingVersion.error.contains(QStringLiteral("Select AWG 2.0 or 3.x")));
        const auto imported = WireGuardConfigImporter::parse(awg, QStringLiteral("awg.conf"), QStringLiteral("2.0"));
        QVERIFY2(imported.ok(), qPrintable(imported.error));
        const QJsonObject settings = QJsonDocument::fromJson(imported.servers.first().settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("awgVersion")).toString(), QStringLiteral("2.0"));
        QCOMPARE(settings.value(QStringLiteral("jc")).toString(), QStringLiteral("5"));
        QCOMPARE(settings.value(QStringLiteral("jmin")).toString(), QStringLiteral("10"));
        QCOMPARE(settings.value(QStringLiteral("jmax")).toString(), QStringLiteral("20"));
        QCOMPARE(settings.value(QStringLiteral("s1")).toString(), QStringLiteral("30"));
    }

    void requiresAwgV3ForRangedPersistentKeepalive()
    {
        const QString ranged = config().replace(QStringLiteral("PersistentKeepalive = 25"),
            QStringLiteral("PersistentKeepalive = 10-20"));
        QVERIFY(!WireGuardConfigImporter::parse(ranged, QStringLiteral("range.conf"), {}).ok());
        QVERIFY(!WireGuardConfigImporter::parse(ranged, QStringLiteral("range.conf"), QStringLiteral("2.0")).ok());
        const auto imported = WireGuardConfigImporter::parse(ranged, QStringLiteral("range.conf"), QStringLiteral("3.x"));
        QVERIFY2(imported.ok(), qPrintable(imported.error));
        const QJsonObject settings = QJsonDocument::fromJson(imported.servers.first().settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("awgVersion")).toString(), QStringLiteral("3.x"));
        QCOMPARE(settings.value(QStringLiteral("keepalive")).toString(), QStringLiteral("10-20"));
    }

    void rejectsV3OnlyFieldsInV2AndMapsV3Booleans()
    {
        const QString v3 = config().replace(QStringLiteral("MTU = 1420"),
            QStringLiteral("MTU = 1420\nS1 = 12\nS2 = 12\nS3 = 12\nS4 = 12\nHeaderProtectionKey = %1\nRandomTrailers = true\nDisableCookies = false").arg(key()));
        const auto wrongGeneration = WireGuardConfigImporter::parse(v3, QStringLiteral("awg3.conf"), QStringLiteral("2.0"));
        QVERIFY(!wrongGeneration.ok());
        QVERIFY(wrongGeneration.error.contains(QStringLiteral("3.x-only")));
        const auto imported = WireGuardConfigImporter::parse(v3, QStringLiteral("awg3.conf"), QStringLiteral("3.x"));
        QVERIFY2(imported.ok(), qPrintable(imported.error));
        const QJsonObject settings = QJsonDocument::fromJson(imported.servers.first().settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("awgVersion")).toString(), QStringLiteral("3.x"));
        QCOMPARE(settings.value(QStringLiteral("headerProtectionKey")).toString(), key());
        QVERIFY(settings.value(QStringLiteral("randomTrailers")).toBool());
        QVERIFY(!settings.value(QStringLiteral("disableCookies")).toBool());
    }

    void rejectsInvalidKeysCidrsAndShellHooks()
    {
        QString invalidKey = config();
        invalidKey.replace(key(), QStringLiteral("not-a-key"));
        QVERIFY(!WireGuardConfigImporter::parse(invalidKey, QStringLiteral("bad.conf"), {}).ok());

        QString invalidCidr = config();
        invalidCidr.replace(QStringLiteral("10.0.0.2/32"), QStringLiteral("10.0.0.2/99"));
        QVERIFY(!WireGuardConfigImporter::parse(invalidCidr, QStringLiteral("bad.conf"), {}).ok());

        QString shellHook = config();
        shellHook.replace(QStringLiteral("MTU = 1420"), QStringLiteral("MTU = 1420\nPostUp = iptables -A OUTPUT"));
        const auto hookResult = WireGuardConfigImporter::parse(shellHook, QStringLiteral("unsafe.conf"), {});
        QVERIFY(!hookResult.ok());
        QVERIFY(hookResult.error.contains(QStringLiteral("will not silently discard")));
    }
};

QTEST_MAIN(WireGuardConfigImporterTests)
#include "test_wireguard_config_importer.moc"
