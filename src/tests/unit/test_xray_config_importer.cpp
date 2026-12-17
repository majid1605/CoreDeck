#include "core/xray_config_importer.h"
#include <QtTest>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

using namespace coredeck;

class XrayConfigImporterTests final : public QObject {
    Q_OBJECT

private slots:
    void importsValidVlessConfig() {
        const QString json = R"({
            "outbounds": [
                {
                    "tag": "proxy",
                    "protocol": "vless",
                    "settings": {
                        "vnext": [{
                            "address": "example.com",
                            "port": 443,
                            "users": [{
                                "id": "11111111-1111-4111-8111-111111111111",
                                "flow": "xtls-rprx-vision"
                            }]
                        }],
                        "futureSettings": {
                            "nullable": null,
                            "array": [1, null, {"nested": ["alpha", false, 3.5]}]
                        }
                    },
                    "futureOutboundField": {"enabled": true, "values": [null, "preserve"]},
                    "streamSettings": {
                        "network": "tcp",
                        "security": "tls",
                        "tlsSettings": {
                            "serverName": "example.com"
                        }
                    }
                }
            ]
        })";

        XrayConfigImporter importer;
        const auto result = importer.import(json);

        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.outbounds.size(), 1);
        QVERIFY(result.outbounds[0].selectable);
        QCOMPARE(result.outbounds[0].protocol, QString("vless"));
        QCOMPARE(result.outbounds[0].address, QString("example.com"));
        QCOMPARE(result.outbounds[0].port, quint16(443));
        QVERIFY(result.outbounds[0].settingsJson.contains("vnext"));
        QVERIFY(result.outbounds[0].settingsJson.contains("streamSettings"));
        QVERIFY(result.outbounds[0].settingsJson.contains("_xrayRawOutbound"));
        const auto stored = QJsonDocument::fromJson(result.outbounds[0].settingsJson.toUtf8()).object();
        const auto raw = QJsonDocument::fromJson(stored.value(QStringLiteral("_xrayRawOutbound")).toString().toUtf8()).object();
        QCOMPARE(raw.value(QStringLiteral("protocol")).toString(), QStringLiteral("vless"));
        const QJsonObject futureSettings = raw.value(QStringLiteral("settings")).toObject()
            .value(QStringLiteral("futureSettings")).toObject();
        QVERIFY(futureSettings.value(QStringLiteral("nullable")).isNull());
        const QJsonArray nestedValues = futureSettings.value(QStringLiteral("array")).toArray();
        QCOMPARE(nestedValues.size(), 3);
        QVERIFY(nestedValues.at(1).isNull());
        QCOMPARE(nestedValues.at(2).toObject().value(QStringLiteral("nested")).toArray().at(0).toString(),
                 QStringLiteral("alpha"));
        QVERIFY(raw.value(QStringLiteral("futureOutboundField")).toObject()
            .value(QStringLiteral("values")).toArray().at(0).isNull());
    }

    void importsMultipleOutbounds() {
        const QString json = R"({
            "outbounds": [
                {
                    "tag": "proxy1",
                    "protocol": "vless",
                    "settings": {
                        "vnext": [{
                            "address": "server1.com",
                            "port": 443,
                            "users": [{"id": "11111111-1111-4111-8111-111111111111"}]
                        }]
                    }
                },
                {
                    "tag": "proxy2",
                    "protocol": "vmess",
                    "settings": {
                        "vnext": [{
                            "address": "server2.com",
                            "port": 8080,
                            "users": [{"id": "22222222-2222-4222-8222-222222222222"}]
                        }]
                    }
                },
                {
                    "tag": "direct",
                    "protocol": "freedom",
                    "settings": {}
                }
            ]
        })";

        XrayConfigImporter importer;
        const auto result = importer.import(json);

        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.outbounds.size(), 3);
        QVERIFY(result.outbounds[0].selectable);
        QVERIFY(result.outbounds[1].selectable);
        QVERIFY(!result.outbounds[2].selectable); // freedom is not selectable
        QCOMPARE(result.outbounds[2].unsupportedReason, QString("Direct/Infrastructure outbound (not a selectable server)"));
    }

    void distinguishesXrayProtocolsFromSingBoxOnlyProtocols() {
        const QString json = R"({
            "outbounds": [
                {"tag": "vless", "protocol": "vless", "settings": {"vnext": [{"address": "a.com", "port": 443, "users": [{"id": "11111111-1111-4111-8111-111111111111"}]}]}},
                {"tag": "vmess", "protocol": "vmess", "settings": {"vnext": [{"address": "b.com", "port": 443, "users": [{"id": "22222222-2222-4222-8222-222222222222"}]}]}},
                {"tag": "trojan", "protocol": "trojan", "settings": {"servers": [{"address": "c.com", "port": 443, "password": "pwd"}]}},
                {"tag": "shadowsocks", "protocol": "shadowsocks", "settings": {"servers": [{"address": "d.com", "port": 443, "method": "aes-256-gcm", "password": "pwd"}]}},
                {"tag": "socks", "protocol": "socks", "settings": {"servers": [{"address": "e.com", "port": 1080}]}},
                {"tag": "http", "protocol": "http", "settings": {"servers": [{"address": "f.com", "port": 8080}]}},
                {"tag": "wireguard", "protocol": "wireguard", "settings": {"secretKey": "key", "peers": [{"endpoint": "k.com:51820", "publicKey": "key"}]}},
                {"tag": "hysteria", "protocol": "hysteria", "settings": {"version": 2, "address": "g.com", "port": 443}},
                {"tag": "masque", "protocol": "masque", "settings": {"address": "m.example.net", "port": 443}},
                {"tag": "hysteria2", "protocol": "hysteria2", "settings": {"servers": [{"address": "g.com", "port": 443, "password": "pwd"}]}},
                {"tag": "tuic", "protocol": "tuic", "settings": {"servers": [{"address": "h.com", "port": 443, "uuid": "1", "password": "pwd"}]}},
                {"tag": "anytls", "protocol": "anytls", "settings": {"servers": [{"address": "i.com", "port": 443, "password": "pwd"}]}},
                {"tag": "naive", "protocol": "naive", "settings": {"servers": [{"address": "j.com", "port": 443, "user": "u", "password": "pwd"}]}},
                {"tag": "shadowtls", "protocol": "shadowtls", "settings": {"servers": [{"address": "l.com", "port": 443, "password": "pwd"}]}},
                {"tag": "ssh", "protocol": "ssh", "settings": {"servers": [{"address": "m.com", "port": 22, "user": "u", "password": "pwd"}]}}
            ]
        })";

        XrayConfigImporter importer;
        const auto result = importer.import(json);

        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.outbounds.size(), 15);
        for (int i = 0; i < 9; ++i)
            QVERIFY2(result.outbounds[i].selectable, qPrintable(result.outbounds[i].protocol));
        for (int i = 9; i < result.outbounds.size(); ++i)
            QVERIFY2(!result.outbounds[i].selectable, qPrintable(result.outbounds[i].protocol));
        QCOMPARE(result.outbounds[6].address, QStringLiteral("k.com"));
        QCOMPARE(result.outbounds[6].port, quint16(51820));
        QCOMPARE(result.outbounds[8].address, QStringLiteral("m.example.net"));
        QCOMPARE(result.outbounds[8].port, quint16(443));
    }

    void rejectsInvalidJson() {
        const QString json = "{ invalid json }";
        XrayConfigImporter importer;
        const auto result = importer.import(json);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains("Invalid JSON"));
    }

    void rejectsMissingOutbounds() {
        const QString json = R"({"dns": {"servers": ["1.1.1.1"]}})";
        XrayConfigImporter importer;
        const auto result = importer.import(json);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains("at least one outbound"));
    }

    void rejectsDuplicateTags() {
        const QString json = R"({
            "outbounds": [
                {"tag": "proxy", "protocol": "vless", "settings": {"vnext": [{"address": "a.com", "port": 443, "users": [{"id": "1"}]}]}},
                {"tag": "proxy", "protocol": "vmess", "settings": {"vnext": [{"address": "b.com", "port": 443, "users": [{"id": "2"}]}]}}
            ]
        })";
        XrayConfigImporter importer;
        const auto result = importer.import(json);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains("Duplicate outbound tag"));
    }

    void rejectsMissingTag() {
        const QString json = R"({
            "outbounds": [
                {"protocol": "vless", "settings": {"vnext": [{"address": "a.com", "port": 443, "users": [{"id": "1"}]}]}}
            ]
        })";
        XrayConfigImporter importer;
        const auto result = importer.import(json);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains("missing required 'tag' field"));
    }

    void rejectsMissingProtocol() {
        const QString json = R"({
            "outbounds": [
                {"tag": "proxy", "settings": {"vnext": [{"address": "a.com", "port": 443, "users": [{"id": "1"}]}]}}
            ]
        })";
        XrayConfigImporter importer;
        const auto result = importer.import(json);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains("missing required 'protocol' field"));
    }

    void detectsDialerProxyDependencies() {
        const QString json = R"({
            "outbounds": [
                {
                    "tag": "dialer",
                    "protocol": "socks",
                    "settings": {"servers": [{"address": "127.0.0.1", "port": 1080}]}
                },
                {
                    "tag": "proxy",
                    "protocol": "vless",
                    "settings": {
                        "vnext": [{
                            "address": "example.com",
                            "port": 443,
                            "users": [{"id": "11111111-1111-4111-8111-111111111111"}]
                        }]
                    },
                    "streamSettings": {
                        "sockopt": {
                            "dialerProxy": "dialer"
                        }
                    }
                }
            ]
        })";

        XrayConfigImporter importer;
        const auto result = importer.import(json);

        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.chainHops.size(), 1);
        QCOMPARE(result.chainHops[0].outboundTag, QString("proxy"));
        QCOMPARE(result.chainHops[0].dialerProxyTags.size(), 1);
        QCOMPARE(result.chainHops[0].dialerProxyTags[0], QString("dialer"));
    }

    void detectsTopLevelProxySettingsDependencies() {
        const QString json = R"({
            "outbounds": [
                {"tag": "dialer", "protocol": "socks", "settings": {"servers": [{"address": "127.0.0.1", "port": 1080}]}},
                {"tag": "proxy", "protocol": "vless",
                 "settings": {"vnext": [{"address": "example.com", "port": 443, "users": [{"id": "11111111-1111-4111-8111-111111111111"}]}]},
                 "proxySettings": {"tag": "dialer", "transportLayer": true}}
            ]
        })";

        const auto result = XrayConfigImporter().import(json);
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.chainHops.size(), 1);
        QCOMPARE(result.chainHops[0].outboundTag, QString("proxy"));
        QCOMPARE(result.chainHops[0].dialerProxyTags, QStringList{QString("dialer")});
    }

    void detectsProxySettingsDependencies() {
        const QString json = R"({
            "outbounds": [
                {
                    "tag": "dialer",
                    "protocol": "socks",
                    "settings": {"servers": [{"address": "127.0.0.1", "port": 1080}]}
                },
                {
                    "tag": "proxy",
                    "protocol": "vless",
                    "settings": {
                        "vnext": [{
                            "address": "example.com",
                            "port": 443,
                            "users": [{"id": "11111111-1111-4111-8111-111111111111"}]
                        }],
                        "proxySettings": {
                            "tag": "dialer"
                        }
                    }
                }
            ]
        })";

        XrayConfigImporter importer;
        const auto result = importer.import(json);

        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.chainHops.size(), 1);
        QCOMPARE(result.chainHops[0].outboundTag, QString("proxy"));
        QCOMPARE(result.chainHops[0].dialerProxyTags[0], QString("dialer"));
    }

    void marksRemovedLayer7ProxySettingsAsUnsupported() {
        const QString json = R"({
            "outbounds": [
                {"tag":"entry","protocol":"socks","settings":{"servers":[{"address":"127.0.0.1","port":1080}]}},
                {"tag":"exit","protocol":"vless","settings":{"vnext":[{"address":"node.example.net","port":443,"users":[{"id":"11111111-1111-4111-8111-111111111111","encryption":"none"}]}]},"proxySettings":{"tag":"entry","transportLayer":false}}
            ]
        })";
        const auto result = XrayConfigImporter().import(json);
        QVERIFY2(result.ok, qPrintable(result.error));
        const auto exit = std::find_if(result.outbounds.cbegin(), result.outbounds.cend(),
            [](const ImportedOutbound& outbound) { return outbound.originalTag == QStringLiteral("exit"); });
        QVERIFY(exit != result.outbounds.cend());
        QVERIFY(!exit->selectable);
        QVERIFY(exit->unsupportedReason.contains(QStringLiteral("Layer-7")));
    }

    void rejectsCircularDependencies() {
        const QString json = R"({
            "outbounds": [
                {
                    "tag": "a",
                    "protocol": "vless",
                    "settings": {"vnext": [{"address": "a.com", "port": 443, "users": [{"id": "1"}]}]},
                    "streamSettings": {"sockopt": {"dialerProxy": "b"}}
                },
                {
                    "tag": "b",
                    "protocol": "vless",
                    "settings": {"vnext": [{"address": "b.com", "port": 443, "users": [{"id": "2"}]}]},
                    "streamSettings": {"sockopt": {"dialerProxy": "a"}}
                }
            ]
        })";
        XrayConfigImporter importer;
        const auto result = importer.import(json);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains("Circular dependency"));
    }

    void rejectsMissingReferences() {
        const QString json = R"({
            "outbounds": [
                {
                    "tag": "proxy",
                    "protocol": "vless",
                    "settings": {"vnext": [{"address": "a.com", "port": 443, "users": [{"id": "1"}]}]},
                    "streamSettings": {"sockopt": {"dialerProxy": "nonexistent"}}
                }
            ]
        })";
        XrayConfigImporter importer;
        const auto result = importer.import(json);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains("references missing outbound tag"));
    }

    void preservesFullRoutingAndArrayInbounds() {
        const QString json = R"({
            "inbounds": [{"tag":"socks","listen":"127.0.0.1","port":1080,"protocol":"socks","settings":{}}],
            "routing": {"domainStrategy":"IPIfNonMatch","rules":[{"type":"field","outboundTag":"proxy"}]},
            "outbounds": [{"tag":"proxy","protocol":"socks","settings":{"servers":[{"address":"127.0.0.1","port":1080}]}}]
        })";
        const auto result = XrayConfigImporter().import(json);
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.inbounds.size(), 1);
        QCOMPARE(result.routing.value(QStringLiteral("domainStrategy")).toString(), QStringLiteral("IPIfNonMatch"));
        QCOMPARE(result.routing.value(QStringLiteral("rules")).toArray().size(), 1);
    }

    void preservesDnsAndRouting() {
        const QString json = R"({
            "dns": {
                "servers": ["8.8.8.8", "1.1.1.1"]
            },
            "routing": {
                "rules": [
                    {"type": "field", "domain": ["geosite:category-ads-all"], "outboundTag": "block"}
                ]
            },
            "outbounds": [
                {"tag": "proxy", "protocol": "vless", "settings": {"vnext": [{"address": "a.com", "port": 443, "users": [{"id": "1"}]}]}}
            ]
        })";
        XrayConfigImporter importer;
        const auto result = importer.import(json);

        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(!result.dns.isEmpty());
        QVERIFY(!result.routing.isEmpty());
        QCOMPARE(result.dns["servers"].toArray().size(), 2);
    }

    void marksUnsupportedProtocols() {
        const QString json = R"({
            "outbounds": [
                {"tag": "proxy", "protocol": "vless", "settings": {"vnext": [{"address": "a.com", "port": 443, "users": [{"id": "1"}]}]}},
                {"tag": "direct", "protocol": "freedom", "settings": {}},
                {"tag": "block", "protocol": "blackhole", "settings": {}},
                {"tag": "dns", "protocol": "dns", "settings": {}},
                {"tag": "unknown", "protocol": "unknownproto", "settings": {}}
            ]
        })";
        XrayConfigImporter importer;
        const auto result = importer.import(json);

        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.outbounds.size(), 5);
        QVERIFY(result.outbounds[0].selectable); // vless
        QVERIFY(!result.outbounds[1].selectable); // freedom
        QVERIFY(!result.outbounds[2].selectable); // blackhole
        QVERIFY(!result.outbounds[3].selectable); // dns
        QVERIFY(!result.outbounds[4].selectable); // unknown
        QVERIFY(result.outbounds[4].unsupportedReason.contains("Unsupported protocol"));
    }

    void extractsAddressAndPortFromSettings() {
        const QString json = R"({
            "outbounds": [
                {
                    "tag": "vless-vnext",
                    "protocol": "vless",
                    "settings": {
                        "vnext": [{
                            "address": "vless.example.com",
                            "port": 8443,
                            "users": [{"id": "1"}]
                        }]
                    }
                },
                {
                    "tag": "vmess-vnext",
                    "protocol": "vmess",
                    "settings": {
                        "vnext": [{
                            "address": "vmess.example.com",
                            "port": 8080,
                            "users": [{"id": "2"}]
                        }]
                    }
                },
                {
                    "tag": "trojan-servers",
                    "protocol": "trojan",
                    "settings": {
                        "servers": [{
                            "address": "trojan.example.com",
                            "port": 443,
                            "password": "pwd"
                        }]
                    }
                },
                {
                    "tag": "socks-servers",
                    "protocol": "socks",
                    "settings": {
                        "servers": [{
                            "address": "socks.example.com",
                            "port": 1080
                        }]
                    }
                }
            ]
        })";

        XrayConfigImporter importer;
        const auto result = importer.import(json);

        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.outbounds.size(), 4);
        QCOMPARE(result.outbounds[0].address, QString("vless.example.com"));
        QCOMPARE(result.outbounds[0].port, quint16(8443));
        QCOMPARE(result.outbounds[1].address, QString("vmess.example.com"));
        QCOMPARE(result.outbounds[1].port, quint16(8080));
        QCOMPARE(result.outbounds[2].address, QString("trojan.example.com"));
        QCOMPARE(result.outbounds[2].port, quint16(443));
        QCOMPARE(result.outbounds[3].address, QString("socks.example.com"));
        QCOMPARE(result.outbounds[3].port, quint16(1080));
    }
};

QTEST_GUILESS_MAIN(XrayConfigImporterTests)
#include "test_xray_config_importer.moc"