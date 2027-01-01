#include "core/share_link_parser.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>
using namespace coredeck;
class ShareLinkParserTests final : public QObject {
    Q_OBJECT
private slots:
    void parsesVlessLink() {
        ShareLinkParser parser;
        const auto result = parser.parse(QStringLiteral("vless://11111111-1111-4111-8111-111111111111@edge.example.com:443?security=tls&sni=cdn.example.com#Edge"), QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        QCOMPARE(result.server->protocol, QStringLiteral("vless"));
        QCOMPARE(result.server->address, QStringLiteral("edge.example.com"));
        QCOMPARE(result.server->port, quint16(443));
        QCOMPARE(result.server->name, QStringLiteral("Edge"));
        const auto settings = QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("security")).toString(), QStringLiteral("tls"));
    }
    void parsesTrojanLink() {
        ShareLinkParser parser;
        const auto result = parser.parse(QStringLiteral("trojan://secret@node.example.com:8443#Node"), QUuid::createUuid());
        QVERIFY(result.server.has_value());
        QCOMPARE(result.server->protocol, QStringLiteral("trojan"));
        QCOMPARE(result.server->port, quint16(8443));
    }
    void parsesVmessBase64Json() {
        ShareLinkParser parser;
        const QByteArray payload = R"({"v":"2","ps":"VMess Node","add":"vmess.example.net","port":"443","id":"11111111-1111-4111-8111-111111111111","net":"ws","tls":"tls"})";
        const QString link = QStringLiteral("vmess://") + QString::fromLatin1(payload.toBase64());
        const auto result = parser.parse(link, QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        QCOMPARE(result.server->protocol, QStringLiteral("vmess"));
        QCOMPARE(result.server->name, QStringLiteral("VMess Node"));
    }
    void parsesShadowsocksBase64Payload() {
        ShareLinkParser parser;
        const QByteArray credentials = QByteArray("chacha20-ietf-poly1305:secret@ss.example.net:8388");
        const QString link = QStringLiteral("ss://") + QString::fromLatin1(credentials.toBase64()) + QStringLiteral("#SS");
        const auto result = parser.parse(link, QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        QCOMPARE(result.server->protocol, QStringLiteral("shadowsocks"));
        QCOMPARE(result.server->port, quint16(8388));
        const auto settings = QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("method")).toString(), QStringLiteral("chacha20-ietf-poly1305"));
        QCOMPARE(settings.value(QStringLiteral("password")).toString(), QStringLiteral("secret"));
    }
    void parsesVlessRealityAndGrpcParameters() {
        ShareLinkParser parser;
        const QString link = QStringLiteral("vless://11111111-1111-4111-8111-111111111111@reality.example.net:443?type=grpc&security=reality&sni=cdn.example.net&pbk=public-key&sid=abcd&fp=chrome&serviceName=tunnel&flow=xtls-rprx-vision#Reality");
        const auto result = parser.parse(link, QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        const auto settings = QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("security")).toString(), QStringLiteral("reality"));
        QCOMPARE(settings.value(QStringLiteral("pbk")).toString(), QStringLiteral("public-key"));
        QCOMPARE(settings.value(QStringLiteral("serviceName")).toString(), QStringLiteral("tunnel"));
        QCOMPARE(settings.value(QStringLiteral("flow")).toString(), QStringLiteral("xtls-rprx-vision"));
    }
    void parsesShadowsocksSip002EncodedCredentials() {
        ShareLinkParser parser;
        const QString credentials = QString::fromLatin1(QByteArray("aes-256-gcm:secret").toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
        const QString link = QStringLiteral("ss://") + credentials + QStringLiteral("@ss.example.net:8388#Office");
        const auto result = parser.parse(link, QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        QCOMPARE(result.server->name, QStringLiteral("Office"));
        const auto settings = QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("method")).toString(), QStringLiteral("aes-256-gcm"));
        QCOMPARE(settings.value(QStringLiteral("password")).toString(), QStringLiteral("secret"));
    }
    void parsesHysteria2ShareLink() {
        ShareLinkParser parser;
        const auto result = parser.parse(QStringLiteral("hysteria2://secret-token@hy2.example.net:443?sni=cdn.example.net&obfs=salamander&obfs-password=pepper&insecure=1#Fast"),
                                         QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        QCOMPARE(result.server->protocol, QStringLiteral("hysteria2"));
        QCOMPARE(result.server->port, quint16(443));
        const auto settings = QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("password")).toString(), QStringLiteral("secret-token"));
        QCOMPARE(settings.value(QStringLiteral("sni")).toString(), QStringLiteral("cdn.example.net"));
        QCOMPARE(settings.value(QStringLiteral("obfsType")).toString(), QStringLiteral("salamander"));
        QCOMPARE(settings.value(QStringLiteral("obfsPassword")).toString(), QStringLiteral("pepper"));
        QVERIFY(settings.value(QStringLiteral("allowInsecure")).toBool());
    }
    void parsesTuicShareLink() {
        ShareLinkParser parser;
        const auto result = parser.parse(QStringLiteral("tuic://11111111-1111-4111-8111-111111111111:secret@tuic.example.net:443?congestion_control=bbr&udp_relay_mode=native&sni=cdn.example.net#TUIC"),
                                         QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        QCOMPARE(result.server->protocol, QStringLiteral("tuic"));
        const auto settings = QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("uuid")).toString(), QStringLiteral("11111111-1111-4111-8111-111111111111"));
        QCOMPARE(settings.value(QStringLiteral("password")).toString(), QStringLiteral("secret"));
        QCOMPARE(settings.value(QStringLiteral("congestionControl")).toString(), QStringLiteral("bbr"));
        QCOMPARE(settings.value(QStringLiteral("udpRelayMode")).toString(), QStringLiteral("native"));
    }
    void parsesAnyTlsShareLink() {
        ShareLinkParser parser;
        const auto result = parser.parse(QStringLiteral("anytls://secret-token@anytls.example.net:443?sni=cdn.example.net&insecure=1#AnyTLS"),
                                         QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        QCOMPARE(result.server->protocol, QStringLiteral("anytls"));
        const auto settings = QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("password")).toString(), QStringLiteral("secret-token"));
        QCOMPARE(settings.value(QStringLiteral("sni")).toString(), QStringLiteral("cdn.example.net"));
        QVERIFY(settings.value(QStringLiteral("allowInsecure")).toBool());
    }
    void parsesShadowTlsShareLink() {
        ShareLinkParser parser;
        const auto result = parser.parse(QStringLiteral("shadowtls://secret-token@st.example.net:443?version=3&sni=cdn.example.net&insecure=1#ShadowTLS"),
                                         QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        QCOMPARE(result.server->protocol, QStringLiteral("shadowtls"));
        QCOMPARE(result.server->address, QStringLiteral("st.example.net"));
        QCOMPARE(result.server->port, quint16(443));
        const auto settings = QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("password")).toString(), QStringLiteral("secret-token"));
        QCOMPARE(settings.value(QStringLiteral("version")).toInt(), 3);
        QCOMPARE(settings.value(QStringLiteral("sni")).toString(), QStringLiteral("cdn.example.net"));
        QVERIFY(settings.value(QStringLiteral("allowInsecure")).toBool());
    }
    void parsesPasswordlessShadowTlsVersionOne() {
        ShareLinkParser parser;
        const auto result = parser.parse(QStringLiteral("shadowtls://st.example.net:443?version=1&sni=cdn.example.net#ShadowTLSv1"),
                                         QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        const auto settings = QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("version")).toInt(), 1);
        QVERIFY(settings.value(QStringLiteral("password")).toString().isEmpty());
    }
    void defaultsShadowTlsVersionToThree() {
        ShareLinkParser parser;
        const auto result = parser.parse(QStringLiteral("shadowtls://secret@st.example.net:443?sni=cdn.example.net#ShadowTLS"),
                                         QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        const auto settings = QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("version")).toInt(), 3);
    }
    void rejectsInvalidShadowTlsVersion() {
        ShareLinkParser parser;
        const auto result = parser.parse(QStringLiteral("shadowtls://secret@st.example.net:443?version=9"),
                                         QUuid::createUuid());
        QVERIFY(!result.server.has_value());
        QVERIFY(result.error.contains(QStringLiteral("version")));
    }
    void parsesNaiveProxyHttpsAndQuicLinks() {
        ShareLinkParser parser;
        const auto https = parser.parse(QStringLiteral("naive+https://user:pass@naive.example.net:443#Naive"),
                                        QUuid::createUuid());
        QVERIFY2(https.server.has_value(), qPrintable(https.error));
        QCOMPARE(https.server->protocol, QStringLiteral("naive"));
        auto settings = QJsonDocument::fromJson(https.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("username")).toString(), QStringLiteral("user"));
        QCOMPARE(settings.value(QStringLiteral("password")).toString(), QStringLiteral("pass"));
        QVERIFY(!settings.value(QStringLiteral("quic")).toBool());
        const auto quic = parser.parse(QStringLiteral("naive+quic://user:pass@naive.example.net:443#NaiveQUIC"),
                                       QUuid::createUuid());
        QVERIFY2(quic.server.has_value(), qPrintable(quic.error));
        settings = QJsonDocument::fromJson(quic.server->settingsJson.toUtf8()).object();
        QVERIFY(settings.value(QStringLiteral("quic")).toBool());
    }
    void parsesSocks5hProviderLinks(){
        ShareLinkParser parser;
        const auto result=parser.parse(QStringLiteral("socks5h://user:pass@proxy.example.net:1080#SOCKS"),QUuid::createUuid());
        QVERIFY2(result.server.has_value(),qPrintable(result.error));
        QCOMPARE(result.server->protocol,QStringLiteral("socks"));
        QCOMPARE(result.server->address,QStringLiteral("proxy.example.net"));
        QCOMPARE(result.server->port,quint16(1080));
        const auto settings=QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("user")).toString(),QStringLiteral("user"));
        QCOMPARE(settings.value(QStringLiteral("password")).toString(),QStringLiteral("pass"));
    }
    void parsesVmessStandardBase64Alphabet() {
        ShareLinkParser parser;
        const QByteArray payload = R"({"v":"2","ps":"?????????>>>>>>>>>","add":"vmess.example.net","port":"443","id":"11111111-1111-4111-8111-111111111111","net":"ws"})";
        const QString encoded = QString::fromLatin1(payload.toBase64());
        QVERIFY2(encoded.contains(QLatin1Char('+')) || encoded.contains(QLatin1Char('/')),
                 "fixture must use the standard Base64 alphabet");
        const auto result = parser.parse(QStringLiteral("vmess://") + encoded, QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        QCOMPARE(result.server->name, QStringLiteral("?????????>>>>>>>>>"));
    }
    void parsesShadowsocksStandardBase64Alphabet() {
        ShareLinkParser parser;
        // Keep the decoded SIP002 URI valid while exercising the standard Base64 alphabet.
        const QByteArray credentials = QByteArray("aes-256-gcm:pw-节试@ss.example.net:8388");
        const QString encoded = QString::fromLatin1(credentials.toBase64());
        QVERIFY2(encoded.contains(QLatin1Char('+')) || encoded.contains(QLatin1Char('/')),
                 "fixture must use the standard Base64 alphabet");
        const auto result = parser.parse(QStringLiteral("ss://") + encoded + QStringLiteral("#SS"), QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        QCOMPARE(result.server->address, QStringLiteral("ss.example.net"));
        QCOMPARE(result.server->port, quint16(8388));
    }
    void reportsInvalidVmessBase64() {
        ShareLinkParser parser;
        const auto result = parser.parse(QStringLiteral("vmess://!!!not-base64!!!"), QUuid::createUuid());
        QVERIFY(!result.server.has_value());
        QVERIFY(!result.error.isEmpty());
    }
    void dropsInternalKeysFromLinkQuery() {
        ShareLinkParser parser;
        const auto result = parser.parse(QStringLiteral(
            "vless://11111111-1111-4111-8111-111111111111@edge.example.com:443"
            "?security=tls&_xrayRawOutbound=%7B%22protocol%22%3A%22freedom%22%7D&_origin=x#Edge"),
            QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        const auto settings = QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("security")).toString(), QStringLiteral("tls"));
        QVERIFY(!settings.contains(QStringLiteral("_xrayRawOutbound")));
        QVERIFY(!settings.contains(QStringLiteral("_origin")));
    }
    void dropsInternalKeysFromVmessJson() {
        ShareLinkParser parser;
        // NOTE: ordinary escaped literal on purpose. Qt 6.4's moc does not emit a
        // meta object for a translation unit that contains a raw string with escaped
        // quotes inside, which made this test target fail to link.
        const QByteArray payload = "{\"v\":\"2\",\"ps\":\"N\",\"add\":\"vmess.example.net\",\"port\":\"443\",\"id\":\"11111111-1111-4111-8111-111111111111\",\"_xrayRawOutbound\":\"{\\\"protocol\\\":\\\"freedom\\\"}\"}";
        const auto result = parser.parse(QStringLiteral("vmess://") + QString::fromLatin1(payload.toBase64()), QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        const auto settings = QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QVERIFY(!settings.contains(QStringLiteral("_xrayRawOutbound")));
        QCOMPARE(settings.value(QStringLiteral("add")).toString(), QStringLiteral("vmess.example.net"));
    }
    void vlessWithoutSecurityParameterMeansNone() {
        ShareLinkParser parser;
        const auto result = parser.parse(QStringLiteral(
            "vless://11111111-1111-4111-8111-111111111111@edge.example.com:443?type=ws&path=%2Fp#Plain"),
            QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        const auto settings = QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("security")).toString(), QStringLiteral("none"));
    }
    void vlessKeepsExplicitSecurity() {
        ShareLinkParser parser;
        const auto result = parser.parse(QStringLiteral(
            "vless://11111111-1111-4111-8111-111111111111@edge.example.com:443?security=tls#Tls"),
            QUuid::createUuid());
        QVERIFY2(result.server.has_value(), qPrintable(result.error));
        const auto settings = QJsonDocument::fromJson(result.server->settingsJson.toUtf8()).object();
        QCOMPARE(settings.value(QStringLiteral("security")).toString(), QStringLiteral("tls"));
    }
    void vmessTlsKeyIsNormalizedToSecurityType() {
        ShareLinkParser parser;
        const auto parseTls = [&](const QByteArray& tlsFragment) {
            const QByteArray payload = QByteArrayLiteral("{\"v\":\"2\",\"ps\":\"N\",\"add\":\"vmess.example.net\",\"port\":\"443\",\"id\":\"11111111-1111-4111-8111-111111111111\",\"net\":\"ws\"")
                + tlsFragment + QByteArray("}");
            const auto result = parser.parse(QStringLiteral("vmess://") + QString::fromLatin1(payload.toBase64()), QUuid::createUuid());
            return QJsonDocument::fromJson(result.server.value().settingsJson.toUtf8()).object();
        };
        QCOMPARE(parseTls(QByteArrayLiteral(",\"tls\":\"tls\"")).value(QStringLiteral("securityType")).toString(), QStringLiteral("tls"));
        QCOMPARE(parseTls(QByteArrayLiteral(",\"tls\":\"\"")).value(QStringLiteral("securityType")).toString(), QStringLiteral("none"));
        QCOMPARE(parseTls(QByteArray()).value(QStringLiteral("securityType")).toString(), QStringLiteral("none"));
    }
    void rejectsUnsupportedAndMalformedLinks() {
        ShareLinkParser parser;
        QVERIFY(!parser.parse(QStringLiteral("ftp://example.com:21"), QUuid::createUuid()).server);
        QVERIFY(!parser.parse(QStringLiteral("vless://bad"), QUuid::createUuid()).server);
        QVERIFY(!parser.parse(QStringLiteral("vmess://%%%"), QUuid::createUuid()).server);
        QVERIFY(!parser.parse(QStringLiteral("vless://id@example.com:0"), QUuid::createUuid()).server);
    }
    void parsesMultipleLinesAndKeepsPerLineErrors() {
        ShareLinkParser parser;
        const QString text = QStringLiteral("# generated by provider\nvless://id@one.example.com:443#One\n// subscription metadata\ninvalid://bad\n; next node\ntrojan://pw@two.example.com:8443#Two");
        const auto results = parser.parseMany(text, QUuid::createUuid());
        QCOMPARE(results.size(), 3);
        QVERIFY(results.at(0).server.has_value());
        QVERIFY(!results.at(1).server.has_value());
        QVERIFY(results.at(2).server.has_value());
    }
};
QTEST_GUILESS_MAIN(ShareLinkParserTests)
#include "test_share_link_parser.moc"
