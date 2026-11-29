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
    void rejectsUnsupportedAndMalformedLinks() {
        ShareLinkParser parser;
        QVERIFY(!parser.parse(QStringLiteral("ftp://example.com:21"), QUuid::createUuid()).server);
        QVERIFY(!parser.parse(QStringLiteral("vless://bad"), QUuid::createUuid()).server);
        QVERIFY(!parser.parse(QStringLiteral("vmess://%%%"), QUuid::createUuid()).server);
        QVERIFY(!parser.parse(QStringLiteral("vless://id@example.com:0"), QUuid::createUuid()).server);
    }
    void parsesMultipleLinesAndKeepsPerLineErrors() {
        ShareLinkParser parser;
        const QString text = QStringLiteral("vless://id@one.example.com:443#One\ninvalid://bad\ntrojan://pw@two.example.com:8443#Two");
        const auto results = parser.parseMany(text, QUuid::createUuid());
        QCOMPARE(results.size(), 3);
        QVERIFY(results.at(0).server.has_value());
        QVERIFY(!results.at(1).server.has_value());
        QVERIFY(results.at(2).server.has_value());
    }
};
QTEST_GUILESS_MAIN(ShareLinkParserTests)
#include "test_share_link_parser.moc"
