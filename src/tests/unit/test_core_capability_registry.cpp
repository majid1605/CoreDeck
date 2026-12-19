#include "core/core_capability_registry.h"

#include <QTest>

using namespace coredeck;

class CoreCapabilityRegistryTests final : public QObject {
    Q_OBJECT

private slots:
    void listsIndependentRuntimeFamilies()
    {
        const auto capabilities = CoreCapabilityRegistry::all();
        QCOMPARE(capabilities.size(), 5);
        QCOMPARE(CoreCapabilityRegistry::forCore(CoreType::Xray).id, QStringLiteral("xray"));
        QCOMPARE(CoreCapabilityRegistry::forCore(CoreType::SingBox).id, QStringLiteral("sing-box"));
        QVERIFY(CoreCapabilityRegistry::forCore(CoreType::Tor).runtimeService);
        QCOMPARE(CoreCapabilityRegistry::forCore(CoreType::Concord).id, QStringLiteral("concord"));
        QVERIFY(CoreCapabilityRegistry::supportsFeature(CoreType::Concord, QStringLiteral("clash-yaml")));
        QVERIFY(CoreCapabilityRegistry::supportsProtocol(CoreType::Concord, QStringLiteral("vless")));
        QVERIFY(!CoreCapabilityRegistry::forCore(CoreType::External).capabilitiesKnown);
    }

    void normalizesShareLinkProtocolAliases()
    {
        QCOMPARE(CoreCapabilityRegistry::normalizeProtocol(QStringLiteral("hy2")),
                 QStringLiteral("hysteria2"));
        QCOMPARE(CoreCapabilityRegistry::normalizeProtocol(QStringLiteral("ss")),
                 QStringLiteral("shadowsocks"));
        QCOMPARE(CoreCapabilityRegistry::normalizeProtocol(QStringLiteral("naive+quic")),
                 QStringLiteral("naive"));
        QVERIFY(CoreCapabilityRegistry::supportsProtocol(CoreType::SingBox, QStringLiteral("hy2")));
        QVERIFY(CoreCapabilityRegistry::supportsProtocol(CoreType::Xray, QStringLiteral("ss")));
    }

    void separatesProtocolsFromTransports()
    {
        QVERIFY(CoreCapabilityRegistry::supportsProtocol(CoreType::Xray, QStringLiteral("vless")));
        QVERIFY(CoreCapabilityRegistry::supportsTransport(CoreType::Xray, QStringLiteral("xhttp")));
        QVERIFY(!CoreCapabilityRegistry::supportsProtocol(CoreType::Xray, QStringLiteral("xhttp")));
        QVERIFY(CoreCapabilityRegistry::supportsTransport(CoreType::Xray, QStringLiteral("websocket")));
        QVERIFY(!CoreCapabilityRegistry::supportsTransport(CoreType::Tor, QStringLiteral("xhttp")));
    }

    void reportsProtocolCompatibilityWithoutChoosingArbitrarily()
    {
        const auto common = CoreCapabilityRegistry::coresForProtocol(QStringLiteral("trojan"));
        QVERIFY(common.contains(CoreType::Xray));
        QVERIFY(common.contains(CoreType::SingBox));
        QVERIFY(!common.contains(CoreType::Tor));

        const auto hy2 = CoreCapabilityRegistry::coresForProtocol(QStringLiteral("hysteria2"));
        QCOMPARE(hy2.size(), 2);
        QVERIFY(hy2.contains(CoreType::SingBox));
        QVERIFY(hy2.contains(CoreType::Concord));
    }

    void exposesCoreSpecificFeatures()
    {
        QVERIFY(CoreCapabilityRegistry::supportsFeature(CoreType::Xray, QStringLiteral("vision")));
        QVERIFY(CoreCapabilityRegistry::supportsFeature(CoreType::SingBox, QStringLiteral("tun")));
        // Generic sing-box must not advertise fork-only transports.
        QVERIFY(!CoreCapabilityRegistry::supportsProtocol(CoreType::SingBox, QStringLiteral("masque")));
        QVERIFY(!CoreCapabilityRegistry::supportsFeature(CoreType::SingBox, QStringLiteral("masque")));
        QVERIFY(!CoreCapabilityRegistry::supportsFeature(CoreType::SingBox, QStringLiteral("amneziawg")));
        QVERIFY(!CoreCapabilityRegistry::supportsFeature(CoreType::SingBox, QStringLiteral("reality-hybrid-keyshare")));

        const auto upstream = CoreCapabilityRegistry::forSingBoxRuntime(false);
        const auto lx = CoreCapabilityRegistry::forSingBoxRuntime(true);
        QCOMPARE(upstream.id, QStringLiteral("sing-box"));
        QCOMPARE(lx.id, QStringLiteral("sing-box-lx"));
        QVERIFY(!upstream.protocols.contains(QStringLiteral("masque")));
        QVERIFY(lx.protocols.contains(QStringLiteral("masque")));
        QVERIFY(lx.transports.contains(QStringLiteral("xhttp")));
        QVERIFY(lx.features.contains(QStringLiteral("amneziawg")));
        QVERIFY(lx.features.contains(QStringLiteral("reality-hybrid-keyshare")));
        QVERIFY(CoreCapabilityRegistry::supportsFeature(CoreType::Tor, QStringLiteral("bridge-scanning")));
        QVERIFY(!CoreCapabilityRegistry::supportsFeature(CoreType::Xray, QStringLiteral("bridge-scanning")));
    }
};

QTEST_GUILESS_MAIN(CoreCapabilityRegistryTests)
#include "test_core_capability_registry.moc"
