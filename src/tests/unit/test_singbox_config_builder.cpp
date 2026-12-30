#include <QObject>

class SingBoxConfigBuilderTests final : public QObject {
    Q_OBJECT
private slots:
    void buildsVlessVmessShadowTlsAndSsh();

    void readsGrpcServiceNameFromShareLinkParameter();

    void buildsVmessShareLinkWithoutTlsAndWithCipher();

    void requiresCredentialsForNonLoopbackListen();

    void buildsWarpMasqueOnlyWithSingBoxLxSelected();

    void buildsXhttpOnlyWithSingBoxLxSelected();

    void rejectsInvalidXhttpModeAndIncompatibleSettings();

    void refusesForkFeatureWhenSelectedBinaryIsNotVerified();

    void buildsHysteria2();
    void buildsHysteria2PortHopping();
    void rejectsInvalidHysteria2PortHopping();
    void buildsTuic();
    void buildsAnyTls();
    void buildsNaive();
    void rejectsMissingCredentialsAndMalformedWireGuardKeys();
    void buildsAmneziaWireGuardOnlyWithSingBoxLxSelected();

    void validatesAmneziaWireGuardGenerationBeforeBuilding();

    void buildsWireGuardUserspaceEndpoint();
    void buildsOrderedMultiHopChain();
    void routesFirstHopDirectlyAndLastHopAsFinalExit();
    void exposesLoopbackTrafficControllerOnReservedApiPort();

    void rejectsPortsWithoutRoomForControllerApi();

    void validatesRequiredOutboundAndOptionalSections();

    void appliesStructuredDnsPolicyAndBootstrapResolver();

    void defaultDnsGoesThroughProxyWithDirectBootstrap();
    void keepsExplicitDirectDnsDetour();
    void translatesRoutingPortsAndRanges();
    void rejectsUnsupportedRoutingRulesInsteadOfDroppingThem();
    void rejectsXrayOnlyDnsHostsOnSingBox();

    void appliesPerInstanceTlsFragmentation();

    void rejectsInvalidTlsFragmentationFallbackDelay();

    void skipsTlsFragmentationForQuicOutbounds();
};


#include "core/singbox_adapter.h"
#include "core/singbox_config_builder.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QtTest>

using namespace coredeck;

namespace {
class ScopedSingBoxLxPreference final {
public:
    ScopedSingBoxLxPreference()
        : hadPrevious_(settings_.contains(QStringLiteral("cores/useSingBoxLx"))),
          previous_(settings_.value(QStringLiteral("cores/useSingBoxLx")))
    {
        settings_.setValue(QStringLiteral("cores/useSingBoxLx"), true);
        settings_.sync();
    }
    ~ScopedSingBoxLxPreference()
    {
        if (hadPrevious_) settings_.setValue(QStringLiteral("cores/useSingBoxLx"), previous_);
        else settings_.remove(QStringLiteral("cores/useSingBoxLx"));
        settings_.sync();
    }
private:
    QSettings settings_;
    bool hadPrevious_{false};
    QVariant previous_;
};
}

SingBoxConfigBuilder verifiedSingBoxLxBuilder();

SingBoxConfigBuilder verifiedSingBoxLxBuilder()
{
    return SingBoxConfigBuilder([] {
        SingBoxRuntimeInfo runtime;
        runtime.valid = true;
        runtime.singBoxLx = true;
        runtime.version = QStringLiteral("1.14.9-lx.56");
        runtime.buildTags = {QStringLiteral("with_gvisor"),QStringLiteral("with_quic"),
            QStringLiteral("with_wireguard"),QStringLiteral("with_utls"),QStringLiteral("with_xhttp"),
            QStringLiteral("with_awg"),QStringLiteral("with_trusttunnel"),QStringLiteral("with_clash_api")};
        return runtime;
    });
}


void SingBoxConfigBuilderTests::buildsVlessVmessShadowTlsAndSsh() {
        Instance instance;instance.id=QUuid::createUuid();instance.name=QStringLiteral("Common protocols");

        Server vless;vless.protocol=QStringLiteral("vless");vless.address=QStringLiteral("vless.example.org");vless.port=443;
        vless.settingsJson=QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","flow":"xtls-rprx-vision","securityType":"tls","sni":"cdn.example.org","transport":"ws","wsPath":"/vless"})");
        auto result=verifiedSingBoxLxBuilder().build(instance,vless);
        QVERIFY2(result.ok,qPrintable(result.error));
        auto outbound=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(outbound.value(QStringLiteral("type")).toString(),QStringLiteral("vless"));
        QCOMPARE(outbound.value(QStringLiteral("uuid")).toString(),QStringLiteral("11111111-1111-4111-8111-111111111111"));
        QCOMPARE(outbound.value(QStringLiteral("transport")).toObject().value(QStringLiteral("path")).toString(),QStringLiteral("/vless"));

        Server vmess;vmess.protocol=QStringLiteral("vmess");vmess.address=QStringLiteral("vmess.example.org");vmess.port=443;
        vmess.settingsJson=QStringLiteral(R"({"uuid":"22222222-2222-4222-8222-222222222222","alterId":"0","security":"auto","securityType":"tls"})");
        result=verifiedSingBoxLxBuilder().build(instance,vmess);
        QVERIFY2(result.ok,qPrintable(result.error));
        outbound=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(outbound.value(QStringLiteral("type")).toString(),QStringLiteral("vmess"));
        QCOMPARE(outbound.value(QStringLiteral("alter_id")).toInt(),0);

        Server shadowTls;shadowTls.protocol=QStringLiteral("shadowtls");shadowTls.address=QStringLiteral("shadow.example.org");shadowTls.port=443;
        shadowTls.settingsJson=QStringLiteral(R"({"version":3,"password":"secret","sni":"www.example.org"})");
        result=verifiedSingBoxLxBuilder().build(instance,shadowTls);
        QVERIFY2(result.ok,qPrintable(result.error));
        outbound=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(outbound.value(QStringLiteral("type")).toString(),QStringLiteral("shadowtls"));
        QCOMPARE(outbound.value(QStringLiteral("version")).toInt(),3);

        Server ssh;ssh.protocol=QStringLiteral("ssh");ssh.address=QStringLiteral("ssh.example.org");ssh.port=22;
        ssh.settingsJson=QStringLiteral(R"({"username":"root","privateKey":"-----BEGIN OPENSSH PRIVATE KEY-----"})");
        result=verifiedSingBoxLxBuilder().build(instance,ssh);
        QVERIFY2(result.ok,qPrintable(result.error));
        outbound=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(outbound.value(QStringLiteral("type")).toString(),QStringLiteral("ssh"));
        QCOMPARE(outbound.value(QStringLiteral("user")).toString(),QStringLiteral("root"));
    }

void SingBoxConfigBuilderTests::readsGrpcServiceNameFromShareLinkParameter() {
    Instance instance;instance.id=QUuid::createUuid();instance.name=QStringLiteral("gRPC");
    Server vless;vless.protocol=QStringLiteral("vless");vless.address=QStringLiteral("grpc.example.org");vless.port=443;
    // Share links carry the gRPC service name as "serviceName".
    vless.settingsJson=QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls","type":"grpc","serviceName":"edge-svc"})");
    auto result=verifiedSingBoxLxBuilder().build(instance,vless);
    QVERIFY2(result.ok,qPrintable(result.error));
    auto outbound=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
    const auto transport=outbound.value(QStringLiteral("transport")).toObject();
    QCOMPARE(transport.value(QStringLiteral("type")).toString(),QStringLiteral("grpc"));
    QCOMPARE(transport.value(QStringLiteral("service_name")).toString(),QStringLiteral("edge-svc"));

    // The native key still wins when both are present.
    vless.settingsJson=QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls","type":"grpc","service_name":"native","serviceName":"link"})");
    result=verifiedSingBoxLxBuilder().build(instance,vless);
    QVERIFY2(result.ok,qPrintable(result.error));
    outbound=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
    QCOMPARE(outbound.value(QStringLiteral("transport")).toObject().value(QStringLiteral("service_name")).toString(),QStringLiteral("native"));
}

void SingBoxConfigBuilderTests::buildsVmessShareLinkWithoutTlsAndWithCipher() {
    Instance instance;instance.id=QUuid::createUuid();instance.name=QStringLiteral("vmess link");
    Server vmess;vmess.protocol=QStringLiteral("vmess");vmess.address=QStringLiteral("vmess.example.org");vmess.port=80;
    // Settings as ShareLinkParser stores a vmess:// link without TLS.
    vmess.settingsJson=QStringLiteral(R"({"id":"22222222-2222-4222-8222-222222222222","aid":"0","net":"ws","path":"/ws","tls":"","securityType":"none","scy":"aes-128-gcm"})");
    auto result=verifiedSingBoxLxBuilder().build(instance,vmess);
    QVERIFY2(result.ok,qPrintable(result.error));
    auto outbound=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
    QVERIFY(!outbound.contains(QStringLiteral("tls")));
    QCOMPARE(outbound.value(QStringLiteral("security")).toString(),QStringLiteral("aes-128-gcm"));

    // With TLS requested the tls object is still produced.
    vmess.settingsJson=QStringLiteral(R"({"id":"22222222-2222-4222-8222-222222222222","net":"ws","tls":"tls","securityType":"tls","scy":"auto"})");
    result=verifiedSingBoxLxBuilder().build(instance,vmess);
    QVERIFY2(result.ok,qPrintable(result.error));
    outbound=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
    QVERIFY(outbound.contains(QStringLiteral("tls")));
}

void SingBoxConfigBuilderTests::requiresCredentialsForNonLoopbackListen() {
    Instance instance;instance.id=QUuid::createUuid();instance.name=QStringLiteral("Listen policy");
    Server vless;vless.protocol=QStringLiteral("vless");vless.address=QStringLiteral("edge.example.org");vless.port=443;
    vless.settingsJson=QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls"})");

    instance.optionsJson=QStringLiteral(R"({"listen":"127.0.0.1"})");
    auto result=verifiedSingBoxLxBuilder().build(instance,vless);
    QVERIFY2(result.ok,qPrintable(result.error));

    instance.optionsJson=QStringLiteral(R"({"listen":"0.0.0.0"})");
    result=verifiedSingBoxLxBuilder().build(instance,vless);
    QVERIFY(!result.ok);
    QVERIFY(result.error.contains(QStringLiteral("username and password")));

    instance.optionsJson=QStringLiteral(R"({"listen":"0.0.0.0","user":"u","pass":"p"})");
    result=verifiedSingBoxLxBuilder().build(instance,vless);
    QVERIFY2(result.ok,qPrintable(result.error));
}

void SingBoxConfigBuilderTests::buildsWarpMasqueOnlyWithSingBoxLxSelected() {
        QSettings settings;
        const QString key = QStringLiteral("cores/useSingBoxLx");
        const bool hadPrevious = settings.contains(key);
        const QVariant previous = settings.value(key);
        settings.setValue(key, false);
        Instance instance; instance.name = QStringLiteral("WARP MASQUE");
        Server server; server.protocol = QStringLiteral("masque");
        server.address = QStringLiteral("162.159.198.2"); server.port = 443;
        server.settingsJson = QString::fromUtf8(R"({"privateKey":"MDECAQEEIAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABoAoGCCqGSM49AwEH","publicKey":"MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEaxfR8uEsQkf4vOblY6RA8ncDfYEt6zOg9KE5RdiYwpZP40Li/hp/m47n60p8D54WK84zV2sxXs7LtkBoN79R9Q==","ip":"172.16.0.2/32","ipv6":"2606:4700:110::2/128","vhttp":"h2","sni":"www.cloudflare.com","uri":"https://cloudflareaccess.com","mtu":1400,"networkList":["tcp"],"idleTimeout":"5m","udpFragment":false})");
        auto result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("sing-box-lx")));
        settings.setValue(key, true);
        result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY2(result.ok, qPrintable(result.error));
        const auto outbound = result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(outbound.value(QStringLiteral("type")).toString(), QStringLiteral("masque"));
        QCOMPARE(outbound.value(QStringLiteral("profile")).toString(), QStringLiteral("cloudflare"));
        QCOMPARE(outbound.value(QStringLiteral("vhttp")).toString(), QStringLiteral("h2"));
        QCOMPARE(outbound.value(QStringLiteral("ip")).toString(), QStringLiteral("172.16.0.2/32"));
        QCOMPARE(outbound.value(QStringLiteral("ipv6")).toString(), QStringLiteral("2606:4700:110::2/128"));
        QCOMPARE(outbound.value(QStringLiteral("uri")).toString(), QStringLiteral("https://cloudflareaccess.com"));
        QCOMPARE(outbound.value(QStringLiteral("mtu")).toInt(), 1400);
        QCOMPARE(outbound.value(QStringLiteral("network_list")).toArray().size(), 1);
        QCOMPARE(outbound.value(QStringLiteral("network_list")).toArray().first().toString(), QStringLiteral("tcp"));
        QCOMPARE(outbound.value(QStringLiteral("tls")).toObject().value(QStringLiteral("server_name")).toString(),
                 QStringLiteral("www.cloudflare.com"));
        QCOMPARE(outbound.value(QStringLiteral("idle_timeout")).toString(), QStringLiteral("5m"));
        QVERIFY(!outbound.contains(QStringLiteral("keep_alive_period")));
        Server h3 = server;
        h3.settingsJson = QStringLiteral(R"({"privateKey":"MDECAQEEIAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABoAoGCCqGSM49AwEH","publicKey":"MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEaxfR8uEsQkf4vOblY6RA8ncDfYEt6zOg9KE5RdiYwpZP40Li/hp/m47n60p8D54WK84zV2sxXs7LtkBoN79R9Q==","ip":"172.16.0.2/32","vhttp":"h3","keepAlivePeriod":"20s"})");
        const auto h3Result = verifiedSingBoxLxBuilder().build(instance, h3);
        QVERIFY2(h3Result.ok, qPrintable(h3Result.error));
        const auto h3Outbound = h3Result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(h3Outbound.value(QStringLiteral("vhttp")).toString(), QStringLiteral("h3"));
        QCOMPARE(h3Outbound.value(QStringLiteral("keep_alive_period")).toString(), QStringLiteral("20s"));

        Server invalidH2Keepalive = server;
        QJsonObject invalidH2Settings = QJsonDocument::fromJson(server.settingsJson.toUtf8()).object();
        invalidH2Settings.insert(QStringLiteral("keepAlivePeriod"), QStringLiteral("20s"));
        invalidH2Keepalive.settingsJson = QString::fromUtf8(QJsonDocument(invalidH2Settings).toJson(QJsonDocument::Compact));
        const auto invalidH2Result = verifiedSingBoxLxBuilder().build(instance, invalidH2Keepalive);
        QVERIFY(!invalidH2Result.ok);
        QVERIFY(invalidH2Result.error.contains(QStringLiteral("cannot be used with vhttp=h2")));
        QVERIFY(!outbound.value(QStringLiteral("udp_fragment")).toBool(true));

        Server invalidKey = server;
        invalidKey.settingsJson = QStringLiteral(R"({"privateKey":"AQ==","publicKey":"Ag==","ip":"172.16.0.2/32"})");
        const auto invalidKeyResult = verifiedSingBoxLxBuilder().build(instance, invalidKey);
        QVERIFY(!invalidKeyResult.ok);
        QVERIFY(invalidKeyResult.error.contains(QStringLiteral("P-256")));

        Server ipv6Only = server;
        ipv6Only.settingsJson = QStringLiteral(R"({"privateKey":"MDECAQEEIAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABoAoGCCqGSM49AwEH","publicKey":"MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEaxfR8uEsQkf4vOblY6RA8ncDfYEt6zOg9KE5RdiYwpZP40Li/hp/m47n60p8D54WK84zV2sxXs7LtkBoN79R9Q==","ipv6":"2606:4700:110::2/128"})");
        const auto ipv6OnlyResult = verifiedSingBoxLxBuilder().build(instance, ipv6Only);
        QVERIFY2(ipv6OnlyResult.ok, qPrintable(ipv6OnlyResult.error));
        const auto ipv6Outbound = ipv6OnlyResult.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QVERIFY(!ipv6Outbound.contains(QStringLiteral("ip")));
        QCOMPARE(ipv6Outbound.value(QStringLiteral("ipv6")).toString(), QStringLiteral("2606:4700:110::2/128"));
        if (hadPrevious) settings.setValue(key, previous); else settings.remove(key);
    }

void SingBoxConfigBuilderTests::buildsXhttpOnlyWithSingBoxLxSelected() {
        QSettings settings;
        const QString key = QStringLiteral("cores/useSingBoxLx");
        const bool hadPrevious = settings.contains(key);
        const QVariant previous = settings.value(key);
        Instance instance; instance.name = QStringLiteral("XHTTP");
        Server server; server.protocol = QStringLiteral("vless");
        server.address = QStringLiteral("edge.example.org"); server.port = 443;
        server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls","transport":"xhttp","path":"/xhttp","xhttpMode":"packet-up","xhttpHost":"cdn.example.org","xhttpHeaders":"{\"X-Test\":\"1\"}","xmux":"{\"max_connections\":\"3-3\"}","sessionPlacement":"header","sessionKey":"X-Session","seqPlacement":"query","seqKey":"seq","sessionTable":"abcdef0123456789","sessionLength":"24-32","uplinkDataPlacement":"header","uplinkDataKey":"X-Data","uplinkChunkSize":"500-1000","uplinkHttpMethod":"POST","xPaddingBytes":"100-1000","xPaddingObfsMode":"true","xPaddingPlacement":"queryInHeader","xPaddingKey":"x_padding","xPaddingHeader":"X-Padding","xPaddingMethod":"repeat-x","noGrpcHeader":"true","scMaxEachPostBytes":"1000000-1000000","scMinPostsIntervalMs":"30-30"})");
        settings.setValue(key, false);
        auto result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("sing-box-lx")));
        settings.setValue(key, true);
        result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY2(result.ok, qPrintable(result.error));
        const auto outbound = result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(outbound.value(QStringLiteral("transport")).toObject().value(QStringLiteral("type")).toString(), QStringLiteral("xhttp"));
        const QJsonObject transport = outbound.value(QStringLiteral("transport")).toObject();
        QCOMPARE(transport.value(QStringLiteral("mode")).toString(), QStringLiteral("packet-up"));
        QCOMPARE(transport.value(QStringLiteral("host")).toString(), QStringLiteral("cdn.example.org"));
        QCOMPARE(transport.value(QStringLiteral("headers")).toObject().value(QStringLiteral("X-Test")).toString(), QStringLiteral("1"));
        QCOMPARE(transport.value(QStringLiteral("session_placement")).toString(), QStringLiteral("header"));
        QCOMPARE(transport.value(QStringLiteral("seq_placement")).toString(), QStringLiteral("query"));
        QCOMPARE(transport.value(QStringLiteral("uplink_data_placement")).toString(), QStringLiteral("header"));
        QCOMPARE(transport.value(QStringLiteral("uplink_http_method")).toString(), QStringLiteral("POST"));
        QCOMPARE(transport.value(QStringLiteral("x_padding_obfs_mode")).toBool(), true);
        QCOMPARE(transport.value(QStringLiteral("no_grpc_header")).toBool(), true);
        QVERIFY(transport.value(QStringLiteral("xmux")).isObject());
        if (hadPrevious) settings.setValue(key, previous); else settings.remove(key);
    }

void SingBoxConfigBuilderTests::rejectsInvalidXhttpModeAndIncompatibleSettings() {
        QSettings settings;
        const QString key = QStringLiteral("cores/useSingBoxLx");
        const bool hadPrevious = settings.contains(key);
        const QVariant previous = settings.value(key);
        settings.setValue(key, true);

        Instance instance; instance.name = QStringLiteral("Invalid XHTTP");
        Server server; server.protocol = QStringLiteral("vless");
        server.address = QStringLiteral("edge.example.org"); server.port = 443;
        server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","transport":"xhttp","xhttpMode":"stream-one","sessionLength":"16"})");
        auto result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("sessionTable")));

        server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","flow":"xtls-rprx-vision","transport":"xhttp"})");
        result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("XTLS-Vision")));

        server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","transport":"xhttp","xhttpMode":"fast-up"})");
        result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("XHTTP mode")));

        if (hadPrevious) settings.setValue(key, previous); else settings.remove(key);
    }

void SingBoxConfigBuilderTests::refusesForkFeatureWhenSelectedBinaryIsNotVerified() {
        QSettings settings;
        const QString key = QStringLiteral("cores/useSingBoxLx");
        const bool hadPrevious = settings.contains(key);
        const QVariant previous = settings.value(key);
        settings.setValue(key, true);

        Instance instance; instance.id = QUuid::createUuid(); instance.name = QStringLiteral("Unverified LX");
        Server server; server.protocol = QStringLiteral("vless");
        server.address = QStringLiteral("edge.example.org"); server.port = 443;
        server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","transport":"xhttp"})");
        SingBoxConfigBuilder builder([] {
            SingBoxRuntimeInfo runtime;
            runtime.error = QStringLiteral("missing with_xhttp build tag");
            return runtime;
        });
        const auto result = builder.build(instance, server);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("not verified")));
        QVERIFY(result.error.contains(QStringLiteral("with_xhttp")));

        if (hadPrevious) settings.setValue(key, previous); else settings.remove(key);
    }

void SingBoxConfigBuilderTests::buildsHysteria2() {
        Instance instance;instance.name=QStringLiteral("HY2");
        Server server;server.protocol=QStringLiteral("hysteria2");server.address=QStringLiteral("hy.example.org");server.port=443;
        server.settingsJson=QStringLiteral(R"({"password":"secret","sni":"cdn.example.org","obfsType":"salamander","obfsPassword":"obfs"})");
        const auto result=verifiedSingBoxLxBuilder().build(instance,server);QVERIFY2(result.ok,qPrintable(result.error));
        const auto out=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(out.value(QStringLiteral("type")).toString(),QStringLiteral("hysteria2"));
        QCOMPARE(out.value(QStringLiteral("tls")).toObject().value(QStringLiteral("server_name")).toString(),QStringLiteral("cdn.example.org"));
        QCOMPARE(out.value(QStringLiteral("obfs")).toObject().value(QStringLiteral("password")).toString(),QStringLiteral("obfs"));
    }

void SingBoxConfigBuilderTests::buildsHysteria2PortHopping() {
        Instance instance;instance.name=QStringLiteral("HY2 hopping");
        Server server;server.protocol=QStringLiteral("hysteria2");server.address=QStringLiteral("hy.example.org");server.port=443;
        server.settingsJson=QStringLiteral(R"({"password":"secret","sni":"hy.example.org","obfsType":"","portHoppingRange":"20000-30000,31000:32000","hopInterval":"45s"})");
        const auto result=verifiedSingBoxLxBuilder().build(instance,server);QVERIFY2(result.ok,qPrintable(result.error));
        const auto out=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QVERIFY(!out.contains(QStringLiteral("server_port")));
        const auto ports=out.value(QStringLiteral("server_ports")).toArray();
        QCOMPARE(ports.size(),2);
        QCOMPARE(ports.at(0).toString(),QStringLiteral("20000:30000"));
        QCOMPARE(ports.at(1).toString(),QStringLiteral("31000:32000"));
        QCOMPARE(out.value(QStringLiteral("hop_interval")).toString(),QStringLiteral("45s"));
        QVERIFY(!out.contains(QStringLiteral("obfs")));
    }

void SingBoxConfigBuilderTests::rejectsInvalidHysteria2PortHopping() {
        Instance instance;instance.name=QStringLiteral("HY2 invalid hopping");
        Server server;server.protocol=QStringLiteral("hysteria2");server.address=QStringLiteral("hy.example.org");server.port=443;
        server.settingsJson=QStringLiteral(R"({"password":"secret","portHoppingRange":"30000-20000"})");
        const auto result=verifiedSingBoxLxBuilder().build(instance,server);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("ordered")));
    }

void SingBoxConfigBuilderTests::buildsTuic() {
        Instance instance;instance.name=QStringLiteral("TUIC");
        Server server;server.protocol=QStringLiteral("tuic");server.address=QStringLiteral("tuic.example.org");server.port=443;
        server.settingsJson=QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","password":"secret","congestionControl":"bbr","udpRelayMode":"native","zeroRtt":true})");
        const auto result=verifiedSingBoxLxBuilder().build(instance,server);QVERIFY2(result.ok,qPrintable(result.error));
        const auto out=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(out.value(QStringLiteral("type")).toString(),QStringLiteral("tuic"));
        QVERIFY(out.value(QStringLiteral("zero_rtt_handshake")).toBool());
    }

void SingBoxConfigBuilderTests::buildsAnyTls() {
        Instance instance;instance.name=QStringLiteral("AnyTLS");
        Server server;server.protocol=QStringLiteral("anytls");server.address=QStringLiteral("any.example.org");server.port=443;
        server.settingsJson=QStringLiteral(R"({"password":"secret","sni":"any.example.org","idleCheck":"20s","idleTimeout":"45s","minIdle":"2"})");
        const auto result=verifiedSingBoxLxBuilder().build(instance,server);QVERIFY2(result.ok,qPrintable(result.error));
        const auto out=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(out.value(QStringLiteral("type")).toString(),QStringLiteral("anytls"));
        QCOMPARE(out.value(QStringLiteral("min_idle_session")).toInt(),2);
    }

void SingBoxConfigBuilderTests::buildsNaive() {
        Instance instance;instance.name=QStringLiteral("Naive");
        Server server;server.protocol=QStringLiteral("naive");server.address=QStringLiteral("naive.example.org");server.port=443;
        server.settingsJson=QStringLiteral(R"({"username":"user","password":"secret","sni":"naive.example.org","extraHeaders":"User-Agent: CoreDeck\nX-Test: yes"})");
        const auto result=verifiedSingBoxLxBuilder().build(instance,server);QVERIFY2(result.ok,qPrintable(result.error));
        const auto out=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(out.value(QStringLiteral("type")).toString(),QStringLiteral("naive"));
        QCOMPARE(out.value(QStringLiteral("extra_headers")).toObject().value(QStringLiteral("X-Test")).toString(),QStringLiteral("yes"));
    }

void SingBoxConfigBuilderTests::rejectsMissingCredentialsAndMalformedWireGuardKeys() {
        Instance instance;instance.name=QStringLiteral("Invalid");
        Server server;server.protocol=QStringLiteral("tuic");server.address=QStringLiteral("edge.example.org");server.port=443;server.settingsJson=QStringLiteral("{}");
        QVERIFY(!verifiedSingBoxLxBuilder().build(instance,server).ok);
        server.protocol=QStringLiteral("wireguard");server.settingsJson=QStringLiteral(R"({"privateKey":"private","peerPublicKey":"public","localAddress":"10.0.0.2/32"})");
        const auto result=verifiedSingBoxLxBuilder().build(instance,server);
        QVERIFY(!result.ok);QVERIFY(result.error.contains(QStringLiteral("32-byte")));
    }

void SingBoxConfigBuilderTests::buildsAmneziaWireGuardOnlyWithSingBoxLxSelected() {
        QSettings settings;
        const QString key = QStringLiteral("cores/useSingBoxLx");
        const bool hadPrevious = settings.contains(key);
        const QVariant previous = settings.value(key);
        Instance instance; instance.name = QStringLiteral("AmneziaWG");
        Server server; server.protocol = QStringLiteral("wireguard");
        server.address = QStringLiteral("wg.example.org"); server.port = 51820;
        server.settingsJson = QStringLiteral(R"({"awgVersion":"3.x","privateKey":"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=","peerPublicKey":"BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB=","localAddress":"10.0.0.2/32","allowedIPs":"0.0.0.0/0","keepalive":"25-35","jc":"10","jmin":"50","jmax":"100","s1":"20","s2":"20","s3":"20","s4":"20","h3":"1000000000-2000000000","id":"www.google.com","ip":"quic","ib":"chrome","headerProtectionKey":"ERERERERERERERERERERERERERERERERERERERERERE=","contentPaddingAddition":"10-100","rekeyAfterTime":"100-120","rekeyTimeout":"3-7","rejectAfterTime":"150-180","keepaliveTimeout":"5-15","maxHandshakeAttempts":"15-20","randomTrailers":"true","disableCookies":"false"})");
        settings.setValue(key, false);
        auto result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("sing-box-lx")));
        settings.setValue(key, true);
        result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY2(result.ok, qPrintable(result.error));
        const auto endpoint = result.document.object().value(QStringLiteral("endpoints")).toArray().first().toObject();
        QCOMPARE(endpoint.value(QStringLiteral("jc")).toInt(), 10);
        QCOMPARE(endpoint.value(QStringLiteral("jmin")).toInt(), 50);
        QCOMPARE(endpoint.value(QStringLiteral("jmax")).toInt(), 100);
        QCOMPARE(endpoint.value(QStringLiteral("h3")).toString(), QStringLiteral("1000000000-2000000000"));
        QCOMPARE(endpoint.value(QStringLiteral("ip")).toString(), QStringLiteral("quic"));
        QCOMPARE(endpoint.value(QStringLiteral("header_protection_key")).toString(), QStringLiteral("ERERERERERERERERERERERERERERERERERERERERERE="));
        QCOMPARE(endpoint.value(QStringLiteral("content_padding_addition")).toString(), QStringLiteral("10-100"));
        QCOMPARE(endpoint.value(QStringLiteral("rekey_after_time")).toString(), QStringLiteral("100-120"));
        QCOMPARE(endpoint.value(QStringLiteral("keepalive_timeout")).toString(), QStringLiteral("5-15"));
        QVERIFY(endpoint.value(QStringLiteral("random_trailers")).toBool());
        QVERIFY(!endpoint.value(QStringLiteral("disable_cookies")).toBool());
        QCOMPARE(endpoint.value(QStringLiteral("peers")).toArray().first().toObject()
                     .value(QStringLiteral("persistent_keepalive_interval")).toString(), QStringLiteral("25-35"));

        Server overlapping = server;
        overlapping.settingsJson = QStringLiteral(R"({"awgVersion":"3.x","privateKey":"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=","peerPublicKey":"BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB=","localAddress":"10.0.0.2/32","h1":"100-200","h2":"150-250","s1":"20","s2":"20","s3":"20","s4":"20","headerProtectionKey":"ERERERERERERERERERERERERERERERERERERERERERE="})");
        const auto overlapResult = verifiedSingBoxLxBuilder().build(instance, overlapping);
        QVERIFY(!overlapResult.ok);
        QVERIFY(overlapResult.error.contains(QStringLiteral("overlap")));
        if (hadPrevious) settings.setValue(key, previous); else settings.remove(key);
    }

void SingBoxConfigBuilderTests::validatesAmneziaWireGuardGenerationBeforeBuilding() {
    ScopedSingBoxLxPreference selectedRuntime;
        Instance instance; instance.name = QStringLiteral("AWG generation");
        Server server; server.protocol = QStringLiteral("wireguard");
        server.address = QStringLiteral("wg.example.org"); server.port = 51820;
        server.settingsJson = QStringLiteral(R"({"privateKey":"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=","peerPublicKey":"BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB=","localAddress":"10.0.0.2/32","allowedIPs":"0.0.0.0/0","jc":"10","jmin":"50","jmax":"100","s1":"20","s2":"20","s3":"20","s4":"20"})");
        auto result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("explicit awgVersion")));

        QJsonObject settings = QJsonDocument::fromJson(server.settingsJson.toUtf8()).object();
        settings.insert(QStringLiteral("awgVersion"), QStringLiteral("2.0"));
        server.settingsJson = QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));
        result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY2(result.ok, qPrintable(result.error));

        settings.insert(QStringLiteral("headerProtectionKey"), QStringLiteral("ERERERERERERERERERERERERERERERERERERERERERE="));
        server.settingsJson = QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));
        result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("AWG 3.x-only")));

        settings.insert(QStringLiteral("awgVersion"), QStringLiteral("1.x"));
        settings.remove(QStringLiteral("headerProtectionKey"));
        server.settingsJson = QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));
        result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("AWG 1.x is not supported")));
    }

void SingBoxConfigBuilderTests::buildsWireGuardUserspaceEndpoint() {
        Instance instance;instance.name=QStringLiteral("WireGuard");
        Server server;server.protocol=QStringLiteral("wireguard");server.address=QStringLiteral("wg.example.org");server.port=51820;
        server.settingsJson=QStringLiteral(R"({"privateKey":"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=","peerPublicKey":"BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB=","localAddress":"10.0.0.2/32, fd00::2/128","allowedIPs":"0.0.0.0/0, ::/0","keepalive":"25","mtu":"1408"})");
        const auto result=verifiedSingBoxLxBuilder().build(instance,server);
        QVERIFY2(result.ok,qPrintable(result.error));
        const auto root=result.document.object();
        const auto endpoint=root.value(QStringLiteral("endpoints")).toArray().first().toObject();
        QCOMPARE(endpoint.value(QStringLiteral("type")).toString(),QStringLiteral("wireguard"));
        QVERIFY(!endpoint.value(QStringLiteral("system")).toBool(true));
        QCOMPARE(endpoint.value(QStringLiteral("peers")).toArray().first().toObject().value(QStringLiteral("port")).toInt(),51820);
        QCOMPARE(root.value(QStringLiteral("route")).toObject().value(QStringLiteral("final")).toString(),QStringLiteral("wg-endpoint"));
    }

void SingBoxConfigBuilderTests::buildsOrderedMultiHopChain() {
        Instance instance;instance.name=QStringLiteral("Chain");
        Server entry;entry.protocol=QStringLiteral("hysteria2");entry.address=QStringLiteral("entry.example.org");entry.port=443;
        entry.settingsJson=QStringLiteral(R"({"password":"entry-secret","sni":"entry.example.org"})");
        Server exit;exit.protocol=QStringLiteral("anytls");exit.address=QStringLiteral("exit.example.org");exit.port=443;
        exit.settingsJson=QStringLiteral(R"({"password":"exit-secret","sni":"exit.example.org"})");
        const auto result=verifiedSingBoxLxBuilder().build(instance,QList<Server>{entry,exit});
        QVERIFY2(result.ok,qPrintable(result.error));
        const auto outbounds=result.document.object().value(QStringLiteral("outbounds")).toArray();
        QCOMPARE(outbounds.size(),3);
        const auto first=outbounds.at(0).toObject();
        const auto second=outbounds.at(1).toObject();
        QCOMPARE(first.value(QStringLiteral("tag")).toString(),QStringLiteral("chain-0"));
        QCOMPARE(second.value(QStringLiteral("tag")).toString(),QStringLiteral("proxy"));
        QCOMPARE(second.value(QStringLiteral("detour")).toString(),QStringLiteral("chain-0"));
        QCOMPARE(result.document.object().value(QStringLiteral("route")).toObject().value(QStringLiteral("final")).toString(),QStringLiteral("proxy"));
    }


void SingBoxConfigBuilderTests::routesFirstHopDirectlyAndLastHopAsFinalExit() {
    Instance instance;instance.name=QStringLiteral("Three hop");
    Server entry;entry.protocol=QStringLiteral("hysteria2");entry.address=QStringLiteral("warp-standin.example.org");entry.port=443;
    entry.settingsJson=QStringLiteral(R"({"password":"entry-secret","sni":"warp-standin.example.org"})");
    Server middle;middle.protocol=QStringLiteral("anytls");middle.address=QStringLiteral("relay.example.org");middle.port=443;
    middle.settingsJson=QStringLiteral(R"({"password":"relay-secret","sni":"relay.example.org"})");
    Server exit;exit.protocol=QStringLiteral("tuic");exit.address=QStringLiteral("exit.example.org");exit.port=443;
    exit.settingsJson=QStringLiteral(R"({"uuid":"22222222-2222-4222-8222-222222222222","password":"exit-pass","sni":"exit.example.org"})");

    const auto result=verifiedSingBoxLxBuilder().build(instance,QList<Server>{entry,middle,exit});
    QVERIFY2(result.ok,qPrintable(result.error));
    const auto outbounds=result.document.object().value(QStringLiteral("outbounds")).toArray();
    QCOMPARE(outbounds.size(),4);

    const auto first=outbounds.at(0).toObject();
    const auto second=outbounds.at(1).toObject();
    const auto third=outbounds.at(2).toObject();
    QCOMPARE(first.value(QStringLiteral("tag")).toString(),QStringLiteral("chain-0"));
    QVERIFY(!first.contains(QStringLiteral("detour")));
    QCOMPARE(second.value(QStringLiteral("tag")).toString(),QStringLiteral("chain-1"));
    QCOMPARE(second.value(QStringLiteral("detour")).toString(),QStringLiteral("chain-0"));
    QCOMPARE(third.value(QStringLiteral("tag")).toString(),QStringLiteral("proxy"));
    QCOMPARE(third.value(QStringLiteral("detour")).toString(),QStringLiteral("chain-1"));
    QCOMPARE(result.document.object().value(QStringLiteral("route")).toObject().value(QStringLiteral("final")).toString(),QStringLiteral("proxy"));
}

void SingBoxConfigBuilderTests::exposesLoopbackTrafficControllerOnReservedApiPort() {
        Instance instance;instance.name=QStringLiteral("Traffic API");instance.socksPort=18080;instance.httpPort=18081;
        Server server;server.protocol=QStringLiteral("hysteria2");server.address=QStringLiteral("traffic.example.org");server.port=443;
        server.settingsJson=QStringLiteral(R"({"password":"secret","sni":"traffic.example.org"})");
        const auto result=verifiedSingBoxLxBuilder().build(instance,server,QStringLiteral("unit-test-secret"));
        QVERIFY2(result.ok,qPrintable(result.error));
        const auto controller=result.document.object().value(QStringLiteral("experimental")).toObject()
            .value(QStringLiteral("clash_api")).toObject().value(QStringLiteral("external_controller")).toString();
        QCOMPARE(controller,QStringLiteral("127.0.0.1:38080"));
        const auto secret=result.document.object().value(QStringLiteral("experimental")).toObject()
            .value(QStringLiteral("clash_api")).toObject().value(QStringLiteral("secret")).toString();
        QCOMPARE(secret,QStringLiteral("unit-test-secret"));
    }

void SingBoxConfigBuilderTests::rejectsPortsWithoutRoomForControllerApi() {
        Instance instance;instance.name=QStringLiteral("Invalid API port");instance.socksPort=45536;instance.httpPort=45537;
        Server server;server.protocol=QStringLiteral("hysteria2");server.address=QStringLiteral("traffic.example.org");server.port=443;
        server.settingsJson=QStringLiteral(R"({"password":"secret"})");
        QVERIFY(!verifiedSingBoxLxBuilder().build(instance,server).ok);
    }

void SingBoxConfigBuilderTests::validatesRequiredOutboundAndOptionalSections() {
        const QByteArray generated=R"({"inbounds":[{"type":"socks"}],"outbounds":[{"type":"hysteria2","tag":"proxy"}],"route":{"final":"proxy"}})";
        QVERIFY(SingBoxAdapter().validateConfig(generated).valid);
        QVERIFY(SingBoxAdapter().validateConfig(R"({"outbounds":[{"type":"direct","tag":"direct"}]})").valid);
        QVERIFY(SingBoxAdapter().validateConfig(R"({"inbounds":[{"type":"socks"}],"outbounds":[{"type":"direct","tag":"direct"}],"route":{"final":"direct"},"future_option":{"keep":true}})").valid);
        QVERIFY(!SingBoxAdapter().validateConfig(R"({"inbounds":[],"outbounds":[]})").valid);
        QVERIFY(!SingBoxAdapter().validateConfig(R"({"outbounds":[{"type":"direct","tag":"direct"}],"route":{"final":"missing"}})").valid);
    }

void SingBoxConfigBuilderTests::appliesStructuredDnsPolicyAndBootstrapResolver() {
        Instance instance;
        instance.name = QStringLiteral("Structured DNS");
        instance.optionsJson = QStringLiteral(R"({"tun":true})");
        instance.dnsJson = QStringLiteral(R"({
            "strategy":"prefer_ipv4",
            "final":"secure",
            "servers":[
                {"tag":"bootstrap","address":"udp://1.1.1.1:53","detour":"direct"},
                {"tag":"secure","address":"https://cloudflare-dns.com/dns-query","addressResolver":"bootstrap","detour":"proxy"}
            ],
            "rules":[{"domainSuffix":["example.org"],"server":"secure"}]
        })");
        Server server;
        server.protocol = QStringLiteral("vless");
        server.address = QStringLiteral("edge.example.org");
        server.port = 443;
        server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls"})");
        const auto result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY2(result.ok, qPrintable(result.error));
        const QJsonObject dns = result.document.object().value(QStringLiteral("dns")).toObject();
        QCOMPARE(dns.value(QStringLiteral("final")).toString(), QStringLiteral("secure"));
        const QJsonArray dnsServers = dns.value(QStringLiteral("servers")).toArray();
        QCOMPARE(dnsServers.size(), 2);
        QCOMPARE(dnsServers.at(1).toObject().value(QStringLiteral("domain_resolver")).toString(),
                 QStringLiteral("bootstrap"));
        QCOMPARE(dnsServers.at(1).toObject().value(QStringLiteral("detour")).toString(),
                 QStringLiteral("proxy"));
        const QJsonArray dnsRules = dns.value(QStringLiteral("rules")).toArray();
        QCOMPARE(dnsRules.size(), 1);
        QCOMPARE(dnsRules.first().toObject().value(QStringLiteral("action")).toString(),
                 QStringLiteral("route"));
        QCOMPARE(result.document.object().value(QStringLiteral("route")).toObject()
                     .value(QStringLiteral("default_domain_resolver")).toString(), QStringLiteral("bootstrap"));
    }

void SingBoxConfigBuilderTests::defaultDnsGoesThroughProxyWithDirectBootstrap() {
        Instance instance;
        instance.name = QStringLiteral("Default DNS");
        Server server;
        server.protocol = QStringLiteral("vless");
        server.address = QStringLiteral("edge.example.org");
        server.port = 443;
        server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls"})");
        const auto result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY2(result.ok, qPrintable(result.error));
        const QJsonObject root = result.document.object();
        const QJsonArray dnsServers = root.value(QStringLiteral("dns")).toObject()
                                          .value(QStringLiteral("servers")).toArray();
        QString bootstrap;
        for (const QJsonValue& value : dnsServers) {
            const QJsonObject dnsServer = value.toObject();
            if (dnsServer.value(QStringLiteral("tag")).toString() == QStringLiteral("coredeck-bootstrap")) {
                bootstrap = dnsServer.value(QStringLiteral("tag")).toString();
                QVERIFY(!dnsServer.contains(QStringLiteral("detour")));
            } else {
                QCOMPARE(dnsServer.value(QStringLiteral("detour")).toString(), QStringLiteral("proxy"));
            }
        }
        QCOMPARE(bootstrap, QStringLiteral("coredeck-bootstrap"));
        QCOMPARE(root.value(QStringLiteral("route")).toObject()
                     .value(QStringLiteral("default_domain_resolver")).toString(), bootstrap);
    }

void SingBoxConfigBuilderTests::keepsExplicitDirectDnsDetour() {
        Instance instance;
        instance.name = QStringLiteral("Direct DNS");
        instance.dnsJson = QStringLiteral(R"({"servers":[{"tag":"plain","address":"udp://9.9.9.9:53","detour":"direct"}]})");
        Server server;
        server.protocol = QStringLiteral("vless");
        server.address = QStringLiteral("edge.example.org");
        server.port = 443;
        server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls"})");
        const auto result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY2(result.ok, qPrintable(result.error));
        const QJsonObject root = result.document.object();
        const QJsonArray dnsServers = root.value(QStringLiteral("dns")).toObject()
                                          .value(QStringLiteral("servers")).toArray();
        QCOMPARE(dnsServers.size(), 1);
        QCOMPARE(dnsServers.first().toObject().value(QStringLiteral("detour")).toString(), QStringLiteral("direct"));
        QCOMPARE(root.value(QStringLiteral("route")).toObject()
                     .value(QStringLiteral("default_domain_resolver")).toString(), QStringLiteral("plain"));
    }

void SingBoxConfigBuilderTests::translatesRoutingPortsAndRanges() {
        Instance instance;
        instance.name = QStringLiteral("Routing ports");
        instance.routingRulesJson = QStringLiteral(R"({"domainStrategy":"IPIfNonMatch","rules":[
            {"type":"field","port":"80,443,8000-9000","network":"tcp","outboundTag":"direct"}]})");
        Server server;
        server.protocol = QStringLiteral("vless");
        server.address = QStringLiteral("edge.example.org");
        server.port = 443;
        server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls"})");
        const auto result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY2(result.ok, qPrintable(result.error));
        const QJsonArray rules = result.document.object().value(QStringLiteral("route")).toObject()
                                     .value(QStringLiteral("rules")).toArray();
        QCOMPARE(rules.size(), 1);
        const QJsonObject rule = rules.first().toObject();
        QCOMPARE(rule.value(QStringLiteral("port")).toArray().size(), 2);
        QCOMPARE(rule.value(QStringLiteral("port_range")).toArray().first().toString(), QStringLiteral("8000:9000"));
        QCOMPARE(rule.value(QStringLiteral("outbound")).toString(), QStringLiteral("direct"));
    }

void SingBoxConfigBuilderTests::rejectsUnsupportedRoutingRulesInsteadOfDroppingThem() {
        const QStringList badRules{
            R"([{"type":"field","inboundTag":["x"],"domain":["full:a.test"],"outboundTag":"direct"}])",
            R"([{"type":"field","outboundTag":"direct"}])",
            R"([{"type":"field","port":"99999","outboundTag":"direct"}])",
            R"([{"type":"field","domain":["full:a.test"],"outboundTag":"unknown-tag"}])",
            R"([{"type":"field","domain":["full:a.test"],"network":"icmp","outboundTag":"direct"}])",
            R"(["not-an-object"])",
            R"({"balancers":[],"rules":[]})",
            R"([{"broken")"};
        for (const QString& json : badRules) {
            Instance instance;
            instance.name = QStringLiteral("Bad routing");
            instance.routingRulesJson = json;
            Server server;
            server.protocol = QStringLiteral("vless");
            server.address = QStringLiteral("edge.example.org");
            server.port = 443;
            server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls"})");
            const auto result = verifiedSingBoxLxBuilder().build(instance, server);
            QVERIFY2(!result.ok, qPrintable(json));
            QVERIFY2(!result.error.isEmpty(), qPrintable(json));
        }
    }

void SingBoxConfigBuilderTests::rejectsXrayOnlyDnsHostsOnSingBox() {
        Instance instance;
        instance.name = QStringLiteral("Xray-only DNS");
        instance.dnsJson = QStringLiteral(R"({"servers":["1.1.1.1"],"hosts":{"example.test":"192.0.2.1"}})");
        Server server;
        server.protocol = QStringLiteral("vless");
        server.address = QStringLiteral("edge.example.org");
        server.port = 443;
        server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111"})");
        const auto result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("hosts")));
    }

void SingBoxConfigBuilderTests::appliesPerInstanceTlsFragmentation() {
        Instance instance;
        instance.name = QStringLiteral("Fragmented sing-box");
        instance.optionsJson = QStringLiteral(R"({"fragmentEnabled":true,"fragmentMode":"record"})");
        Server server;
        server.protocol = QStringLiteral("vless");
        server.address = QStringLiteral("edge.example.org");
        server.port = 443;
        server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls","sni":"cdn.example.org"})");
        const auto result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY2(result.ok, qPrintable(result.error));
        const auto outbound = result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QCOMPARE(outbound.value(QStringLiteral("tls")).toObject().value(QStringLiteral("fragment")).toString(), QStringLiteral("record"));
    }

void SingBoxConfigBuilderTests::rejectsInvalidTlsFragmentationFallbackDelay() {
        Instance instance;
        instance.name = QStringLiteral("Invalid fragment delay");
        instance.optionsJson = QStringLiteral(R"({"fragmentEnabled":true,"fragmentMode":"segment","fragmentFallbackDelay":"soon"})");
        Server server;
        server.protocol = QStringLiteral("vless");
        server.address = QStringLiteral("edge.example.org");
        server.port = 443;
        server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls","sni":"cdn.example.org"})");
        const auto result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("fallback delay")));
    }

void SingBoxConfigBuilderTests::skipsTlsFragmentationForQuicOutbounds() {
        Instance instance;
        instance.name = QStringLiteral("QUIC without TCP fragment");
        instance.optionsJson = QStringLiteral(R"({"fragmentEnabled":true,"fragmentMode":"record"})");
        Server server;
        server.protocol = QStringLiteral("hysteria2");
        server.address = QStringLiteral("hy.example.org");
        server.port = 443;
        server.settingsJson = QStringLiteral(R"({"password":"secret","sni":"hy.example.org"})");
        const auto result = verifiedSingBoxLxBuilder().build(instance, server);
        QVERIFY2(result.ok, qPrintable(result.error));
        const auto outbound = result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QVERIFY(!outbound.value(QStringLiteral("tls")).toObject().contains(QStringLiteral("fragment")));
    }

QTEST_GUILESS_MAIN(SingBoxConfigBuilderTests)



#include "test_singbox_config_builder.moc"
