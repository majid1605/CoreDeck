#include "test_xray_config_builder.h"

#include "core/xray_config_builder.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QtTest>

using namespace coredeck;

void XrayConfigBuilderTests::buildsVlessConfigWithIndependentLocalPorts() {
        Instance instance;instance.name=QStringLiteral("Work");instance.socksPort=12080;instance.httpPort=12081;
        Server server;server.name=QStringLiteral("Node");server.protocol=QStringLiteral("vless");server.address=QStringLiteral("edge.example.net");server.port=443;
        server.settingsJson=QStringLiteral(R"({"user":"11111111-1111-4111-8111-111111111111","security":"tls","sni":"cdn.example.net"})");
        const auto result=XrayConfigBuilder().build(instance,server);QVERIFY2(result.ok,qPrintable(result.error));
        const auto root=result.document.object();const auto inbounds=root.value(QStringLiteral("inbounds")).toArray();
        QCOMPARE(inbounds.size(),2);QCOMPARE(inbounds.at(0).toObject().value(QStringLiteral("port")).toInt(),12080);QCOMPARE(inbounds.at(1).toObject().value(QStringLiteral("port")).toInt(),12081);
        const auto proxy=root.value(QStringLiteral("outbounds")).toArray().first().toObject();QCOMPARE(proxy.value(QStringLiteral("protocol")).toString(),QStringLiteral("vless"));
    }

void XrayConfigBuilderTests::buildsTrojanAndShadowsocksOutbounds() {
        Instance instance;instance.name=QStringLiteral("Default");
        Server trojan;trojan.name=QStringLiteral("T");trojan.protocol=QStringLiteral("trojan");trojan.address=QStringLiteral("t.example.net");trojan.port=443;trojan.settingsJson=QStringLiteral(R"({"user":"secret"})");
        auto result=XrayConfigBuilder().build(instance,trojan);QVERIFY2(result.ok,qPrintable(result.error));QCOMPARE(result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject().value(QStringLiteral("protocol")).toString(),QStringLiteral("trojan"));
        Server ss;ss.name=QStringLiteral("S");ss.protocol=QStringLiteral("shadowsocks");ss.address=QStringLiteral("s.example.net");ss.port=8388;ss.settingsJson=QStringLiteral(R"({"method":"chacha20-ietf-poly1305","password":"secret"})");
        result=XrayConfigBuilder().build(instance,ss);QVERIFY2(result.ok,qPrintable(result.error));QCOMPARE(result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject().value(QStringLiteral("protocol")).toString(),QStringLiteral("shadowsocks"));
    }

void XrayConfigBuilderTests::acceptsServerDialogFieldNamesForVlessAndVmess() {
        Instance instance;instance.id=QUuid::createUuid();instance.name=QStringLiteral("UI fields");
        Server vless;vless.protocol=QStringLiteral("vless");vless.address=QStringLiteral("vless.example.net");vless.port=443;
        vless.settingsJson=QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","transport":"ws","securityType":"tls","sni":"cdn.example.net","wsPath":"/edge","wsHost":"cdn.example.net","allowInsecure":true})");
        auto result=XrayConfigBuilder().build(instance,vless);
        QVERIFY2(result.ok,qPrintable(result.error));
        auto outbound=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        auto stream=outbound.value(QStringLiteral("streamSettings")).toObject();
        QCOMPARE(stream.value(QStringLiteral("network")).toString(),QStringLiteral("ws"));
        QCOMPARE(stream.value(QStringLiteral("security")).toString(),QStringLiteral("tls"));
        QCOMPARE(stream.value(QStringLiteral("wsSettings")).toObject().value(QStringLiteral("path")).toString(),QStringLiteral("/edge"));
        // Xray 25+ refuses to start when allowInsecure is present.
        QVERIFY(!stream.value(QStringLiteral("tlsSettings")).toObject().contains(QStringLiteral("allowInsecure")));

        Server vmess;vmess.protocol=QStringLiteral("vmess");vmess.address=QStringLiteral("vmess.example.net");vmess.port=443;
        vmess.settingsJson=QStringLiteral(R"({"uuid":"22222222-2222-4222-8222-222222222222","alterId":"0","security":"auto","transport":"tcp","securityType":"tls"})");
        result=XrayConfigBuilder().build(instance,vmess);
        QVERIFY2(result.ok,qPrintable(result.error));
        outbound=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        stream=outbound.value(QStringLiteral("streamSettings")).toObject();
        QCOMPARE(stream.value(QStringLiteral("security")).toString(),QStringLiteral("tls"));
        QCOMPARE(outbound.value(QStringLiteral("settings")).toObject().value(QStringLiteral("vnext")).toArray().first().toObject()
            .value(QStringLiteral("users")).toArray().first().toObject().value(QStringLiteral("security")).toString(),QStringLiteral("auto"));
    }

void XrayConfigBuilderTests::includesFingerprintInTlsSettingsForVlessAndVmess() {
        Instance instance;instance.id=QUuid::createUuid();instance.name=QStringLiteral("Fingerprint test");
        Server vless;vless.protocol=QStringLiteral("vless");vless.address=QStringLiteral("vless.example.net");vless.port=443;
        vless.settingsJson=QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls","sni":"cdn.example.net","fp":"chrome"})");
        auto result=XrayConfigBuilder().build(instance,vless);
        QVERIFY2(result.ok,qPrintable(result.error));
        auto outbound=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        auto stream=outbound.value(QStringLiteral("streamSettings")).toObject();
        auto tls=stream.value(QStringLiteral("tlsSettings")).toObject();
        QCOMPARE(tls.value(QStringLiteral("fingerprint")).toString(),QStringLiteral("chrome"));
        // allowInsecure should NOT be present
        QVERIFY(!tls.contains(QStringLiteral("allowInsecure")));

        // Test VMess with fingerprint
        Server vmess;vmess.protocol=QStringLiteral("vmess");vmess.address=QStringLiteral("vmess.example.net");vmess.port=443;
        vmess.settingsJson=QStringLiteral(R"({"uuid":"22222222-2222-4222-8222-222222222222","alterId":"0","security":"auto","securityType":"tls","fp":"firefox"})");
        result=XrayConfigBuilder().build(instance,vmess);
        QVERIFY2(result.ok,qPrintable(result.error));
        outbound=result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        stream=outbound.value(QStringLiteral("streamSettings")).toObject();
        tls=stream.value(QStringLiteral("tlsSettings")).toObject();
        QCOMPARE(tls.value(QStringLiteral("fingerprint")).toString(),QStringLiteral("firefox"));
    }

void XrayConfigBuilderTests::rejectsMalformedServerSettingsAndUnsupportedProtocols() {
        Instance instance;instance.name=QStringLiteral("Default");Server server;server.name=QStringLiteral("Broken");server.protocol=QStringLiteral("vless");server.address=QStringLiteral("edge.example.net");server.port=443;server.settingsJson=QStringLiteral("{");
        QVERIFY(!XrayConfigBuilder().build(instance,server).ok);server.protocol=QStringLiteral("unknown");server.settingsJson=QStringLiteral("{}");QVERIFY(!XrayConfigBuilder().build(instance,server).ok);
    }

void XrayConfigBuilderTests::buildsTwoHopChainThroughPreviousOutbound() {
        Instance instance;instance.name=QStringLiteral("Chained");
        Server entry;entry.name=QStringLiteral("Entry");entry.protocol=QStringLiteral("vless");entry.address=QStringLiteral("entry.example.net");entry.port=443;
        entry.settingsJson=QStringLiteral(R"({"user":"11111111-1111-4111-8111-111111111111","security":"tls"})");
        Server exit;exit.name=QStringLiteral("Exit");exit.protocol=QStringLiteral("trojan");exit.address=QStringLiteral("exit.example.net");exit.port=8443;
        exit.settingsJson=QStringLiteral(R"({"user":"secret"})");
        const auto result=XrayConfigBuilder().build(instance,QList<Server>{entry,exit});
        QVERIFY2(result.ok,qPrintable(result.error));
        const auto outbounds=result.document.object().value(QStringLiteral("outbounds")).toArray();
        QCOMPARE(outbounds.size(),4);
        // The exit hop comes first: Xray sends unmatched traffic (DNS included) to the first outbound.
        QCOMPARE(outbounds.at(0).toObject().value(QStringLiteral("tag")).toString(),QStringLiteral("proxy"));
        QCOMPARE(outbounds.at(1).toObject().value(QStringLiteral("tag")).toString(),QStringLiteral("chain-0"));
        QCOMPARE(outbounds.at(0).toObject().value(QStringLiteral("streamSettings")).toObject().value(QStringLiteral("sockopt")).toObject().value(QStringLiteral("dialerProxy")).toString(),QStringLiteral("chain-0"));
        QCOMPARE(result.document.object().value(QStringLiteral("routing")).toObject().value(QStringLiteral("rules")).toArray().size(),1);
    }

void XrayConfigBuilderTests::buildsImportedNativeOutboundsAndRemapsDialerProxy() {
        Instance instance; instance.name = QStringLiteral("Imported chain");
        Server entry; entry.name = QStringLiteral("Local SOCKS hop"); entry.protocol = QStringLiteral("socks");
        entry.address = QStringLiteral("127.0.0.1"); entry.port = 10810;
        entry.settingsJson = QStringLiteral(R"({"servers":[{"address":"127.0.0.1","port":10810}],"_xrayRawOutbound":"{\"tag\":\"local-hop\",\"protocol\":\"socks\",\"settings\":{\"servers\":[{\"address\":\"127.0.0.1\",\"port\":10810}]}}"})");

        Server exit; exit.name = QStringLiteral("Imported VLESS Reality"); exit.protocol = QStringLiteral("vless");
        exit.address = QStringLiteral("edge.example.net"); exit.port = 8444;
        exit.settingsJson = QStringLiteral(R"({"vnext":[{"address":"edge.example.net","port":8444,"users":[{"id":"11111111-1111-4111-8111-111111111111","encryption":"none","flow":"xtls-rprx-vision"}]}],"streamSettings":{"network":"grpc","security":"reality","realitySettings":{"serverName":"cover.example.net","fingerprint":"chrome","publicKey":"public-key","shortId":"0123456789abcdef"},"grpcSettings":{"serviceName":"edge"},"sockopt":{"dialerProxy":"local-hop"}},"_xrayRawOutbound":"{\"tag\":\"imported-exit\",\"protocol\":\"vless\",\"settings\":{\"vnext\":[{\"address\":\"edge.example.net\",\"port\":8444,\"users\":[{\"id\":\"11111111-1111-4111-8111-111111111111\",\"flow\":\"xtls-rprx-vision\"}]}]},\"streamSettings\":{\"network\":\"grpc\",\"security\":\"reality\",\"realitySettings\":{\"serverName\":\"cover.example.net\",\"fingerprint\":\"chrome\",\"publicKey\":\"public-key\",\"shortId\":\"0123456789abcdef\"},\"grpcSettings\":{\"serviceName\":\"edge\"},\"sockopt\":{\"dialerProxy\":\"local-hop\"},\"futureField\":{\"nullable\":null,\"values\":[1,null,{\"nested\":\"preserve\"}]}}}"})");

        const auto result = XrayConfigBuilder().build(instance, QList<Server>{entry, exit});
        QVERIFY2(result.ok, qPrintable(result.error));
        const auto outbounds = result.document.object().value(QStringLiteral("outbounds")).toArray();
        const auto proxy = outbounds.at(0).toObject();
        QCOMPARE(proxy.value(QStringLiteral("tag")).toString(), QStringLiteral("proxy"));
        QCOMPARE(proxy.value(QStringLiteral("protocol")).toString(), QStringLiteral("vless"));
        const auto proxyUser = proxy.value(QStringLiteral("settings")).toObject().value(QStringLiteral("vnext")).toArray().first().toObject()
            .value(QStringLiteral("users")).toArray().first().toObject();
        QCOMPARE(proxyUser.value(QStringLiteral("id")).toString(),
            QStringLiteral("11111111-1111-4111-8111-111111111111"));
        QCOMPARE(proxyUser.value(QStringLiteral("encryption")).toString(), QStringLiteral("none"));
        QCOMPARE(proxy.value(QStringLiteral("streamSettings")).toObject().value(QStringLiteral("security")).toString(), QStringLiteral("reality"));
        QCOMPARE(proxy.value(QStringLiteral("streamSettings")).toObject().value(QStringLiteral("realitySettings")).toObject()
            .value(QStringLiteral("publicKey")).toString(), QStringLiteral("public-key"));
        QCOMPARE(proxy.value(QStringLiteral("streamSettings")).toObject().value(QStringLiteral("sockopt")).toObject()
            .value(QStringLiteral("dialerProxy")).toString(), QStringLiteral("chain-0"));
        const QJsonObject futureField = proxy.value(QStringLiteral("streamSettings")).toObject()
            .value(QStringLiteral("futureField")).toObject();
        QVERIFY(futureField.value(QStringLiteral("nullable")).isNull());
        const QJsonArray futureValues = futureField.value(QStringLiteral("values")).toArray();
        QCOMPARE(futureValues.size(), 3);
        QVERIFY(futureValues.at(1).isNull());
        QCOMPARE(futureValues.at(2).toObject().value(QStringLiteral("nested")).toString(), QStringLiteral("preserve"));
        const auto firstHop = outbounds.at(1).toObject();
        QCOMPARE(firstHop.value(QStringLiteral("protocol")).toString(), QStringLiteral("socks"));
        QCOMPARE(firstHop.value(QStringLiteral("settings")).toObject().value(QStringLiteral("servers")).toArray().first().toObject()
            .value(QStringLiteral("port")).toInt(), 10810);
    }

void XrayConfigBuilderTests::remapsImportedTopLevelProxySettingsDependency() {
        Instance instance; instance.name = QStringLiteral("Legacy proxySettings");
        Server entry; entry.name = QStringLiteral("Entry"); entry.protocol = QStringLiteral("socks");
        entry.address = QStringLiteral("127.0.0.1"); entry.port = 10810;
        entry.settingsJson = QStringLiteral(R"({"_xrayRawOutbound":"{\"tag\":\"entry\",\"protocol\":\"socks\",\"settings\":{\"servers\":[{\"address\":\"127.0.0.1\",\"port\":10810}]}}"})");
        Server exit; exit.name = QStringLiteral("Exit"); exit.protocol = QStringLiteral("vless");
        exit.address = QStringLiteral("edge.example.net"); exit.port = 443;
        exit.settingsJson = QStringLiteral(R"({"_xrayRawOutbound":"{\"tag\":\"exit\",\"protocol\":\"vless\",\"settings\":{\"vnext\":[{\"address\":\"edge.example.net\",\"port\":443,\"users\":[{\"id\":\"11111111-1111-4111-8111-111111111111\"}]}]},\"proxySettings\":{\"tag\":\"entry\",\"transportLayer\":true}}"})");
        const auto result = XrayConfigBuilder().build(instance, QList<Server>{entry, exit});
        QVERIFY2(result.ok, qPrintable(result.error));
        const auto proxy = result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QVERIFY(!proxy.contains(QStringLiteral("proxySettings")));
        QCOMPARE(proxy.value(QStringLiteral("streamSettings")).toObject().value(QStringLiteral("sockopt")).toObject()
            .value(QStringLiteral("dialerProxy")).toString(), QStringLiteral("chain-0"));
    }

void XrayConfigBuilderTests::remapsLegacyNestedProxySettingsDependency() {
        Instance instance; instance.name = QStringLiteral("Nested legacy chain");
        Server entry; entry.name = QStringLiteral("Entry"); entry.protocol = QStringLiteral("socks");
        entry.address = QStringLiteral("127.0.0.1"); entry.port = 10810;
        entry.settingsJson = QStringLiteral(R"({"_xrayRawOutbound":"{\"tag\":\"entry\",\"protocol\":\"socks\",\"settings\":{\"servers\":[{\"address\":\"127.0.0.1\",\"port\":10810}]}}"})");
        Server exit; exit.name = QStringLiteral("Exit"); exit.protocol = QStringLiteral("vless");
        exit.address = QStringLiteral("edge.example.net"); exit.port = 443;
        exit.settingsJson = QStringLiteral(R"({"_xrayRawOutbound":"{\"tag\":\"exit\",\"protocol\":\"vless\",\"settings\":{\"vnext\":[{\"address\":\"edge.example.net\",\"port\":443,\"users\":[{\"id\":\"11111111-1111-4111-8111-111111111111\",\"encryption\":\"none\"}]}],\"proxySettings\":{\"tag\":\"entry\",\"transportLayer\":true}}}"})");
        const auto result = XrayConfigBuilder().build(instance, QList<Server>{entry, exit});
        QVERIFY2(result.ok, qPrintable(result.error));
        const QJsonObject primary = result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
        QVERIFY(!primary.value(QStringLiteral("settings")).toObject().contains(QStringLiteral("proxySettings")));
        QCOMPARE(primary.value(QStringLiteral("streamSettings")).toObject().value(QStringLiteral("sockopt")).toObject()
            .value(QStringLiteral("dialerProxy")).toString(), QStringLiteral("chain-0"));
    }

void XrayConfigBuilderTests::rejectsImportedOutboundWithMissingDialerHop() {
        Instance instance; instance.name = QStringLiteral("Missing dialer");
        Server exit; exit.name = QStringLiteral("Exit"); exit.protocol = QStringLiteral("vless");
        exit.address = QStringLiteral("edge.example.net"); exit.port = 443;
        exit.settingsJson = QStringLiteral(R"({"_xrayRawOutbound":"{\"tag\":\"exit\",\"protocol\":\"vless\",\"settings\":{\"vnext\":[{\"address\":\"edge.example.net\",\"port\":443,\"users\":[{\"id\":\"11111111-1111-4111-8111-111111111111\",\"encryption\":\"none\"}]}]},\"streamSettings\":{\"sockopt\":{\"dialerProxy\":\"missing-entry\"}}}"})");
        const auto result = XrayConfigBuilder().build(instance, exit);
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("dial-through dependency")));
    }

void XrayConfigBuilderTests::rejectsRemovedLayer7ProxySettings() {
        Instance instance; instance.name = QStringLiteral("Removed legacy layer-7 chain");
        Server entry; entry.name = QStringLiteral("Entry"); entry.protocol = QStringLiteral("socks");
        entry.address = QStringLiteral("127.0.0.1"); entry.port = 10810;
        entry.settingsJson = QStringLiteral(R"({"_xrayRawOutbound":"{\"tag\":\"entry\",\"protocol\":\"socks\",\"settings\":{\"servers\":[{\"address\":\"127.0.0.1\",\"port\":10810}]}}"})");
        Server exit; exit.name = QStringLiteral("Exit"); exit.protocol = QStringLiteral("vless");
        exit.address = QStringLiteral("edge.example.net"); exit.port = 443;
        exit.settingsJson = QStringLiteral(R"({"_xrayRawOutbound":"{\"tag\":\"exit\",\"protocol\":\"vless\",\"settings\":{\"vnext\":[{\"address\":\"edge.example.net\",\"port\":443,\"users\":[{\"id\":\"11111111-1111-4111-8111-111111111111\",\"encryption\":\"none\"}]}]},\"proxySettings\":{\"tag\":\"entry\",\"transportLayer\":false}}"})");
        const auto result = XrayConfigBuilder().build(instance, QList<Server>{entry, exit});
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("Layer-7 proxySettings")));
    }

void XrayConfigBuilderTests::appliesPerInstanceDnsAndAdditionalRoutingRules() {
        Instance instance;instance.name=QStringLiteral("DNS test");instance.dnsJson=QStringLiteral(R"({"servers":["9.9.9.9","149.112.112.112"],"queryStrategy":"UseIPv4"})");instance.routingRulesJson=QStringLiteral(R"([{"type":"field","domain":["geosite:category-ads-all"],"outboundTag":"block"}])");
        Server server;server.name=QStringLiteral("Node");server.protocol=QStringLiteral("trojan");server.address=QStringLiteral("node.example.net");server.port=443;server.settingsJson=QStringLiteral(R"({"password":"secret"})");
        const auto result=XrayConfigBuilder().build(instance,server);QVERIFY2(result.ok,qPrintable(result.error));const auto root=result.document.object();QCOMPARE(root.value(QStringLiteral("dns")).toObject().value(QStringLiteral("servers")).toArray().size(),2);const auto rules=root.value(QStringLiteral("routing")).toObject().value(QStringLiteral("rules")).toArray();QCOMPARE(rules.size(),2);QCOMPARE(rules.at(0).toObject().value(QStringLiteral("outboundTag")).toString(),QStringLiteral("block"));
    }

void XrayConfigBuilderTests::rejectsMalformedPerInstanceDnsAndRouting() {
        Instance instance;instance.name=QStringLiteral("Invalid network config");instance.dnsJson=QStringLiteral("{");Server server;server.name=QStringLiteral("Node");server.protocol=QStringLiteral("trojan");server.address=QStringLiteral("node.example.net");server.port=443;server.settingsJson=QStringLiteral(R"({"password":"secret"})");QVERIFY(!XrayConfigBuilder().build(instance,server).ok);instance.dnsJson=QStringLiteral(R"({"servers":["1.1.1.1"]})");instance.routingRulesJson=QStringLiteral("{}");QVERIFY(!XrayConfigBuilder().build(instance,server).ok);
    }

void XrayConfigBuilderTests::rejectsMissingProtocolCredentials() {
        Instance instance;instance.name=QStringLiteral("Default");
        Server server;server.name=QStringLiteral("Incomplete");server.protocol=QStringLiteral("vless");server.address=QStringLiteral("node.example.net");server.port=443;server.settingsJson=QStringLiteral("{}");
        const auto result=XrayConfigBuilder().build(instance,server);QVERIFY(!result.ok);QVERIFY(result.error.contains(QStringLiteral("UUID")));
    }

void XrayConfigBuilderTests::buildsVmessAndRejectsIncompleteReality() {
        Instance instance;instance.name=QStringLiteral("Default");
        Server vmess;vmess.name=QStringLiteral("VMess");vmess.protocol=QStringLiteral("vmess");vmess.address=QStringLiteral("vmess.example.net");vmess.port=443;
        vmess.settingsJson=QStringLiteral(R"({"id":"22222222-2222-4222-8222-222222222222","aid":0,"net":"ws","tls":"tls","sni":"cdn.example.net"})");
        const auto result=XrayConfigBuilder().build(instance,vmess);QVERIFY2(result.ok,qPrintable(result.error));
        QCOMPARE(result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject().value(QStringLiteral("protocol")).toString(),QStringLiteral("vmess"));
        Server reality;reality.name=QStringLiteral("Reality");reality.protocol=QStringLiteral("vless");reality.address=QStringLiteral("reality.example.net");reality.port=443;
        reality.settingsJson=QStringLiteral(R"({"user":"11111111-1111-4111-8111-111111111111","security":"reality","sni":"reality.example.net"})");
        const auto invalid=XrayConfigBuilder().build(instance,reality);QVERIFY(!invalid.ok);QVERIFY(invalid.error.contains(QStringLiteral("public key")));
    }


void XrayConfigBuilderTests::appliesPerInstanceFinalMaskFragmentation() {
    Instance instance;
    instance.name = QStringLiteral("Fragmented");
    instance.optionsJson = QStringLiteral(R"({"fragmentEnabled":true,"fragmentPackets":"tlshello","fragmentLengths":"3-5,6-8,10-20","fragmentDelays":"10-20","fragmentMaxSplit":"3-6"})");
    Server server;
    server.protocol = QStringLiteral("vless");
    server.address = QStringLiteral("edge.example.net");
    server.port = 443;
    server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls","sni":"cdn.example.net"})");
    const auto result = XrayConfigBuilder().build(instance, server);
    QVERIFY2(result.ok, qPrintable(result.error));
    const auto outbound = result.document.object().value(QStringLiteral("outbounds")).toArray().first().toObject();
    const auto stream = outbound.value(QStringLiteral("streamSettings")).toObject();
    const auto tcp = stream.value(QStringLiteral("finalmask")).toObject().value(QStringLiteral("tcp")).toArray();
    QCOMPARE(tcp.size(), 1);
    QCOMPARE(tcp.first().toObject().value(QStringLiteral("type")).toString(), QStringLiteral("fragment"));
    const auto settings = tcp.first().toObject().value(QStringLiteral("settings")).toObject();
    QCOMPARE(settings.value(QStringLiteral("packets")).toString(), QStringLiteral("tlshello"));
    QCOMPARE(settings.value(QStringLiteral("lengths")).toArray().size(), 3);
    QCOMPARE(settings.value(QStringLiteral("delays")).toArray().first().toString(), QStringLiteral("10-20"));
    QCOMPARE(settings.value(QStringLiteral("maxSplit")).toString(), QStringLiteral("3-6"));
}

void XrayConfigBuilderTests::rejectsInvalidFinalMaskFragmentationSettings() {
    Instance instance;
    instance.name = QStringLiteral("Invalid Fragment");
    instance.optionsJson = QStringLiteral(R"({"fragmentEnabled":true,"fragmentLengths":"0-5"})");
    Server server;
    server.protocol = QStringLiteral("vless");
    server.address = QStringLiteral("edge.example.net");
    server.port = 443;
    server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls"})");
    const auto result = XrayConfigBuilder().build(instance, server);
    QVERIFY(!result.ok);
    QVERIFY(result.error.contains(QStringLiteral("lengths")));
}

void XrayConfigBuilderTests::requiresCredentialsForNonLoopbackListen() {
    Instance instance;
    instance.id = QUuid::createUuid();
    instance.name = QStringLiteral("Listen policy");
    Server server;
    server.protocol = QStringLiteral("vless");
    server.address = QStringLiteral("edge.example.net");
    server.port = 443;
    server.settingsJson = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls"})");

    for (const QString& listen : {QStringLiteral("127.0.0.1"), QStringLiteral("::1"), QStringLiteral("localhost")}) {
        instance.optionsJson = QStringLiteral(R"({"listen":"%1"})").arg(listen);
        const auto result = XrayConfigBuilder().build(instance, server);
        QVERIFY2(result.ok, qPrintable(listen + QStringLiteral(": ") + result.error));
    }
    for (const QString& listen : {QStringLiteral("0.0.0.0"), QStringLiteral("::"), QStringLiteral("192.168.1.20")}) {
        instance.optionsJson = QStringLiteral(R"({"listen":"%1"})").arg(listen);
        const auto result = XrayConfigBuilder().build(instance, server);
        QVERIFY2(!result.ok, qPrintable(listen));
        QVERIFY(result.error.contains(QStringLiteral("username and password")));
    }
    // A password alone is not enough.
    instance.optionsJson = QStringLiteral(R"({"listen":"0.0.0.0","user":"u"})");
    QVERIFY(!XrayConfigBuilder().build(instance, server).ok);
    // With credentials a non-loopback listener is allowed.
    instance.optionsJson = QStringLiteral(R"({"listen":"0.0.0.0","user":"u","pass":"p"})");
    const auto allowed = XrayConfigBuilder().build(instance, server);
    QVERIFY2(allowed.ok, qPrintable(allowed.error));
}

QTEST_GUILESS_MAIN(XrayConfigBuilderTests)
