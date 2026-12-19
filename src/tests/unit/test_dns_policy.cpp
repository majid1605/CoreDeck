#include "domain/dns_policy.h"

#include <QtTest>

using namespace coredeck;

class DnsPolicyTests final : public QObject {
    Q_OBJECT

private slots:
    void convertsLegacyDnsServerListsForBothCores()
    {
        const DnsPolicyResult result = DnsPolicy::build(
            QStringLiteral(R"({"servers":["1.1.1.1","8.8.8.8"]})"));
        QVERIFY2(result.ok, qPrintable(result.error));
        const QJsonArray singServers = result.singBox.value(QStringLiteral("servers")).toArray();
        QCOMPARE(singServers.size(), 2);
        QCOMPARE(singServers.at(0).toObject().value(QStringLiteral("type")).toString(), QStringLiteral("udp"));
        QCOMPARE(singServers.at(0).toObject().value(QStringLiteral("server")).toString(), QStringLiteral("1.1.1.1"));
        QCOMPARE(result.singBox.value(QStringLiteral("final")).toString(), QStringLiteral("dns-1"));
        const QJsonArray xrayServers = result.xray.value(QStringLiteral("servers")).toArray();
        QCOMPARE(xrayServers.size(), 2);
        QCOMPARE(xrayServers.at(1).toObject().value(QStringLiteral("address")).toString(), QStringLiteral("8.8.8.8"));
        QCOMPARE(result.xray.value(QStringLiteral("queryStrategy")).toString(), QStringLiteral("AsIs"));
    }

    void buildsStructuredUdpAndHttpsPolicy()
    {
        const QString json = QStringLiteral(R"({
            "strategy":"ipv6_only",
            "final":"secure",
            "disableCache":true,
            "independentCache":false,
            "servers":[
                {"tag":"plain","address":"udp://1.1.1.1:53","detour":"direct"},
                {"tag":"secure","address":"https://1.1.1.1:8443/dns-query","detour":"direct","domains":["full:example.com"]}
            ],
            "rules":[
                {"domainSuffix":["example.org"],"server":"plain"},
                {"domainKeyword":["internal"],"server":"secure"}
            ]
        })");
        const DnsPolicyResult result = DnsPolicy::build(json);
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(result.singBox.value(QStringLiteral("strategy")).toString(), QStringLiteral("ipv6_only"));
        QCOMPARE(result.singBox.value(QStringLiteral("final")).toString(), QStringLiteral("secure"));
        QVERIFY(result.singBox.value(QStringLiteral("disable_cache")).toBool());
        QVERIFY(!result.singBox.value(QStringLiteral("independent_cache")).toBool());
        const QJsonArray servers = result.singBox.value(QStringLiteral("servers")).toArray();
        QCOMPARE(servers.size(), 2);
        QCOMPARE(servers.at(1).toObject().value(QStringLiteral("type")).toString(), QStringLiteral("https"));
        QCOMPARE(servers.at(1).toObject().value(QStringLiteral("path")).toString(), QStringLiteral("/dns-query"));
        QCOMPARE(servers.at(1).toObject().value(QStringLiteral("server_port")).toInt(), 8443);
        QCOMPARE(servers.at(1).toObject().value(QStringLiteral("tls")).toObject()
                     .value(QStringLiteral("enabled")).toBool(), true);
        const QJsonArray rules = result.singBox.value(QStringLiteral("rules")).toArray();
        QCOMPARE(rules.size(), 2);
        QCOMPARE(rules.at(0).toObject().value(QStringLiteral("action")).toString(), QStringLiteral("route"));
        QCOMPARE(rules.at(0).toObject().value(QStringLiteral("domain_suffix")).toArray().first().toString(),
                 QStringLiteral("example.org"));
        QCOMPARE(result.xray.value(QStringLiteral("queryStrategy")).toString(), QStringLiteral("UseIPv6"));
        QCOMPARE(result.xray.value(QStringLiteral("servers")).toArray().at(0).toObject()
                     .value(QStringLiteral("address")).toString(),
                 QStringLiteral("https://1.1.1.1:8443/dns-query"));
    }

    void mapsXrayDomainSelectorPrefixesToSingBoxRuleFields()
    {
        const DnsPolicyResult result = DnsPolicy::build(QStringLiteral(
            R"({"servers":["1.1.1.1"],"rules":[
                {"domain":["full:one.example"],"server":"dns-1"},
                {"domain":["domain:two.example"],"server":"dns-1"},
                {"domain":["keyword:three"],"server":"dns-1"},
                {"domainSuffix":["four.example"],"server":"dns-1"},
                {"domainKeyword":["five"],"server":"dns-1"},
                {"domainRegex":["^six\\.example$"],"server":"dns-1"}
            ]})"));
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.singBoxError.isEmpty());
        const QJsonArray rules = result.singBox.value(QStringLiteral("rules")).toArray();
        QCOMPARE(rules.size(), 6);
        QCOMPARE(rules.at(0).toObject().value(QStringLiteral("domain")).toArray().first().toString(),
                 QStringLiteral("one.example"));
        QCOMPARE(rules.at(1).toObject().value(QStringLiteral("domain_suffix")).toArray().first().toString(),
                 QStringLiteral("two.example"));
        QCOMPARE(rules.at(2).toObject().value(QStringLiteral("domain_keyword")).toArray().first().toString(),
                 QStringLiteral("three"));
        QCOMPARE(rules.at(3).toObject().value(QStringLiteral("domain_suffix")).toArray().first().toString(),
                 QStringLiteral("four.example"));
        QCOMPARE(rules.at(4).toObject().value(QStringLiteral("domain_keyword")).toArray().first().toString(),
                 QStringLiteral("five"));
        QCOMPARE(rules.at(5).toObject().value(QStringLiteral("domain_regex")).toArray().first().toString(),
                 QStringLiteral("^six\\.example$"));
    }

    void mapsFinalResolverToXrayServerOrder()
    {
        const DnsPolicyResult result = DnsPolicy::build(QString::fromUtf8(
            R"({"final":"secondary","servers":[{"tag":"primary","address":"1.1.1.1"},{"tag":"secondary","address":"8.8.8.8"}]})"));
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.xrayError.isEmpty());
        const QJsonArray servers = result.xray.value(QStringLiteral("servers")).toArray();
        QCOMPARE(servers.first().toObject().value(QStringLiteral("tag")).toString(),
                 QStringLiteral("secondary"));
    }

    void mapsFinalResolverAndCacheSemanticsPerCore()
    {
        const DnsPolicyResult result = DnsPolicy::build(QStringLiteral(
            R"({"final":"secondary","independentCache":true,"servers":[{"tag":"primary","address":"1.1.1.1"},{"tag":"secondary","address":"8.8.8.8"}]})"));
        QVERIFY(result.ok);
        QVERIFY(result.xrayError.contains(QStringLiteral("Independent DNS cache")));
        const QJsonArray xrayServers = result.xray.value(QStringLiteral("servers")).toArray();
        QVERIFY(xrayServers.isEmpty());
        const QJsonArray singServers = result.singBox.value(QStringLiteral("servers")).toArray();
        QCOMPARE(singServers.size(), 2);
        QCOMPARE(result.singBox.value(QStringLiteral("final")).toString(), QStringLiteral("secondary"));
        QVERIFY(result.singBox.value(QStringLiteral("independent_cache")).toBool());
    }

    void rejectsUnknownFinalAndDuplicateTags()
    {
        auto result = DnsPolicy::build(QStringLiteral(
            R"({"servers":[{"tag":"one","address":"1.1.1.1"}],"final":"missing"})"));
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("unknown server tag")));

        result = DnsPolicy::build(QStringLiteral(
            R"({"servers":[{"tag":"same","address":"1.1.1.1"},{"tag":"same","address":"8.8.8.8"}]})"));
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("unique")));
    }

    void rejectsInvalidAddressesAndResolverRules()
    {
        auto result = DnsPolicy::build(QStringLiteral(
            R"({"servers":[{"tag":"bad","address":"udp://not a host:53"}]})"));
        QVERIFY(!result.ok);

        result = DnsPolicy::build(QStringLiteral(
            R"({"servers":[{"tag":"one","address":"1.1.1.1"}],"rules":[{"domainSuffix":["example.com"],"server":"missing"}]})"));
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("unknown server tag")));

        result = DnsPolicy::build(QStringLiteral(
            R"({"servers":[{"tag":"one","address":"1.1.1.1"}],"rules":[{"ipCidr":["10.0.0.0/8"],"server":"one"}]})"));
        QVERIFY(result.ok);
        QVERIFY(!result.xrayError.isEmpty());
        QVERIFY(result.singBox.value(QStringLiteral("rules")).toArray().first().toObject()
                    .contains(QStringLiteral("ip_cidr")));
    }

    void preservesXrayOnlyServerOptionsAndRejectsLossySingBoxConversion()
    {
        const DnsPolicyResult result = DnsPolicy::build(QStringLiteral(
            R"({"servers":[{"address":"223.5.5.5","port":53,"tag":"dns-upstream","expectIPs":["geoip:private"],"clientIp":"192.0.2.1"}]})"));
        QVERIFY(result.ok);
        const QJsonObject xrayServer = result.xray.value(QStringLiteral("servers")).toArray().first().toObject();
        QCOMPARE(xrayServer.value(QStringLiteral("tag")).toString(), QStringLiteral("dns-upstream"));
        QCOMPARE(xrayServer.value(QStringLiteral("expectIPs")).toArray().first().toString(),
                 QStringLiteral("geoip:private"));
        QCOMPARE(xrayServer.value(QStringLiteral("clientIp")).toString(), QStringLiteral("192.0.2.1"));
        QVERIFY(!result.singBoxError.isEmpty());
    }

    void preservesHostsOnlyLegacyXrayDns()
    {
        const DnsPolicyResult result = DnsPolicy::build(QStringLiteral(
            R"({"hosts":{"internal.example":"192.0.2.10"},"tag":"legacy-dns"})"));
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.xrayError.isEmpty());
        QVERIFY(!result.singBoxError.isEmpty());
        QCOMPARE(result.xray.value(QStringLiteral("hosts")).toObject()
                     .value(QStringLiteral("internal.example")).toString(), QStringLiteral("192.0.2.10"));
        QCOMPARE(result.xray.value(QStringLiteral("tag")).toString(), QStringLiteral("legacy-dns"));
    }

    void preservesLegacyXrayHostsGeositeAndAsIsStrategy()
    {
        const DnsPolicyResult result = DnsPolicy::build(QStringLiteral(
            R"({"queryStrategy":"AsIs","hosts":{"example.test":"192.0.2.10"},"servers":[{"address":"1.1.1.1","port":53,"domains":["geosite:cn"]}]})"));
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.singBoxError.contains(QStringLiteral("geosite")));
        QCOMPARE(result.xray.value(QStringLiteral("queryStrategy")).toString(), QStringLiteral("AsIs"));
        QCOMPARE(result.xray.value(QStringLiteral("hosts")).toObject()
                     .value(QStringLiteral("example.test")).toString(), QStringLiteral("192.0.2.10"));
        const QJsonArray servers = result.xray.value(QStringLiteral("servers")).toArray();
        QCOMPARE(servers.first().toObject().value(QStringLiteral("domains")).toArray().first().toString(),
                 QStringLiteral("geosite:cn"));
        const DnsPolicyResult tagged = DnsPolicy::build(QStringLiteral(
            R"({"servers":[{"address":"223.5.5.5","tag":"direct-dns-1"}]})"));
        QVERIFY(tagged.ok);
        QCOMPARE(tagged.xray.value(QStringLiteral("servers")).toArray().first().toObject()
                     .value(QStringLiteral("tag")).toString(), QStringLiteral("direct-dns-1"));
        QVERIFY(!result.singBox.contains(QStringLiteral("strategy")));
    }

    void requiresBootstrapResolverForHostnameEndpointsAndDetectsCycles()
    {
        auto result = DnsPolicy::build(QStringLiteral(
            R"({"servers":[{"tag":"bootstrap","address":"udp://1.1.1.1:53"},{"tag":"secure","address":"https://dns.google/dns-query","addressResolver":"bootstrap"}],"final":"secure"})"));
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.xrayError.contains(QStringLiteral("addressResolver")));
        QVERIFY(result.singBoxError.isEmpty());
        const QJsonArray servers = result.singBox.value(QStringLiteral("servers")).toArray();
        QCOMPARE(servers.at(1).toObject().value(QStringLiteral("domain_resolver")).toString(),
                 QStringLiteral("bootstrap"));

        result = DnsPolicy::build(QStringLiteral(
            R"({"servers":[{"tag":"one","address":"https://dns.one/dns-query"},{"tag":"two","address":"https://dns.two/dns-query"}]})"));
        QVERIFY(result.ok);
        QVERIFY(result.singBoxError.contains(QStringLiteral("addressResolver")));

        result = DnsPolicy::build(QStringLiteral(
            R"({"servers":[{"tag":"one","address":"udp://1.1.1.1:53","addressResolver":"two"},{"tag":"two","address":"udp://8.8.8.8:53","addressResolver":"one"}]})"));
        QVERIFY(!result.ok);
        QVERIFY(result.error.contains(QStringLiteral("cycle")));
    }

    void rejectsPreferenceStrategiesForXrayWithoutChangingSingBoxPolicy()
    {
        const DnsPolicyResult result = DnsPolicy::build(QStringLiteral(
            R"({"strategy":"prefer_ipv4","servers":["1.1.1.1"]})"));
        QVERIFY(result.ok);
        QVERIFY(result.xrayError.contains(QStringLiteral("preference")));
        QCOMPARE(result.singBox.value(QStringLiteral("strategy")).toString(), QStringLiteral("prefer_ipv4"));
    }

    void rejectsUnsupportedCoreSpecificSemanticsInsteadOfDroppingThem()
    {
        auto result = DnsPolicy::build(QStringLiteral(
            R"({"servers":[{"tag":"one","address":"https://1.1.1.1:8443/dns-query","detour":"proxy"}]})"));
        QVERIFY(result.ok);
        QVERIFY(!result.xrayError.isEmpty());
        QVERIFY(result.singBox.value(QStringLiteral("servers")).toArray().first().toObject()
                    .value(QStringLiteral("detour")).toString() == QStringLiteral("proxy"));

        result = DnsPolicy::build(QStringLiteral(
            R"({"servers":[{"tag":"one","address":"tls://1.1.1.1:853"}]})"));
        QVERIFY(result.ok);
        QVERIFY(!result.xrayError.isEmpty());
        QCOMPARE(result.singBox.value(QStringLiteral("servers")).toArray().first().toObject()
                     .value(QStringLiteral("type")).toString(), QStringLiteral("tls"));
    }
};

QTEST_GUILESS_MAIN(DnsPolicyTests)
#include "test_dns_policy.moc"
