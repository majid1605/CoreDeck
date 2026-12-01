#include "core/singbox_adapter.h"
#include "core/singbox_config_builder.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QtTest>
using namespace coredeck;
class SingBoxConfigBuilderTests final : public QObject {
    Q_OBJECT
private slots:
    void buildsHysteria2() {
        Instance instance;instance.name=QStringLiteral("HY2");
        Server server;server.protocol=QStringLiteral("hysteria2");server.address=QStringLiteral("hy.example.org");server.port=443;
        server.settingsJson=QStringLiteral(R"({"password":"secret","sni":"cdn.example.org","obfsType":"salamander","obfsPassword":"obfs"})");
        const auto result=SingBoxConfigBuilder().build(instance,server);QVERIFY2(result.ok,qPrintable(result.error));
        const auto out=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(out.value(QStringLiteral("type")).toString(),QStringLiteral("hysteria2"));
        QCOMPARE(out.value(QStringLiteral("tls")).toObject().value(QStringLiteral("server_name")).toString(),QStringLiteral("cdn.example.org"));
        QCOMPARE(out.value(QStringLiteral("obfs")).toObject().value(QStringLiteral("password")).toString(),QStringLiteral("obfs"));
    }
    void buildsTuic() {
        Instance instance;instance.name=QStringLiteral("TUIC");
        Server server;server.protocol=QStringLiteral("tuic");server.address=QStringLiteral("tuic.example.org");server.port=443;
        server.settingsJson=QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","password":"secret","congestionControl":"bbr","udpRelayMode":"native","zeroRtt":true})");
        const auto result=SingBoxConfigBuilder().build(instance,server);QVERIFY2(result.ok,qPrintable(result.error));
        const auto out=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(out.value(QStringLiteral("type")).toString(),QStringLiteral("tuic"));
        QVERIFY(out.value(QStringLiteral("zero_rtt_handshake")).toBool());
    }
    void buildsAnyTls() {
        Instance instance;instance.name=QStringLiteral("AnyTLS");
        Server server;server.protocol=QStringLiteral("anytls");server.address=QStringLiteral("any.example.org");server.port=443;
        server.settingsJson=QStringLiteral(R"({"password":"secret","sni":"any.example.org","idleCheck":"20s","idleTimeout":"45s","minIdle":"2"})");
        const auto result=SingBoxConfigBuilder().build(instance,server);QVERIFY2(result.ok,qPrintable(result.error));
        const auto out=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(out.value(QStringLiteral("type")).toString(),QStringLiteral("anytls"));
        QCOMPARE(out.value(QStringLiteral("min_idle_session")).toInt(),2);
    }
    void buildsNaive() {
        Instance instance;instance.name=QStringLiteral("Naive");
        Server server;server.protocol=QStringLiteral("naive");server.address=QStringLiteral("naive.example.org");server.port=443;
        server.settingsJson=QStringLiteral(R"({"username":"user","password":"secret","sni":"naive.example.org","extraHeaders":"User-Agent: CoreDeck\nX-Test: yes"})");
        const auto result=SingBoxConfigBuilder().build(instance,server);QVERIFY2(result.ok,qPrintable(result.error));
        const auto out=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(out.value(QStringLiteral("type")).toString(),QStringLiteral("naive"));
        QCOMPARE(out.value(QStringLiteral("extra_headers")).toObject().value(QStringLiteral("X-Test")).toString(),QStringLiteral("yes"));
    }
    void rejectsMissingCredentialsAndWireGuardUntilEndpointRouting() {
        Instance instance;instance.name=QStringLiteral("Invalid");
        Server server;server.protocol=QStringLiteral("tuic");server.address=QStringLiteral("edge.example.org");server.port=443;server.settingsJson=QStringLiteral("{}");
        QVERIFY(!SingBoxConfigBuilder().build(instance,server).ok);
        server.protocol=QStringLiteral("wireguard");server.settingsJson=QStringLiteral(R"({"privateKey":"private","peerPublicKey":"public","localAddress":"10.0.0.2/32"})");
        const auto result=SingBoxConfigBuilder().build(instance,server);
        QVERIFY(!result.ok);QVERIFY(result.error.contains(QStringLiteral("Endpoint API")));
    }
    void validatesRequiredInboundAndProxyRoute() {
        const QByteArray valid=R"({"inbounds":[{"type":"socks"}],"outbounds":[{"type":"hysteria2","tag":"proxy"}],"route":{"final":"proxy"}})";
        QVERIFY(SingBoxAdapter().validateConfig(valid).valid);
        QVERIFY(!SingBoxAdapter().validateConfig(R"({"inbounds":[],"outbounds":[]})").valid);
    }
};
QTEST_GUILESS_MAIN(SingBoxConfigBuilderTests)
#include "test_singbox_config_builder.moc"
