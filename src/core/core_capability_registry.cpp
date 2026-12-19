#include "core/core_capability_registry.h"

#include <algorithm>

namespace coredeck {
namespace {

CoreCapability xray()
{
    return {
        CoreType::Xray,
        QStringLiteral("xray"),
        QStringLiteral("Xray"),
        {QStringLiteral("vless"), QStringLiteral("vmess"), QStringLiteral("trojan"),
         QStringLiteral("shadowsocks"), QStringLiteral("socks"), QStringLiteral("http")},
        {QStringLiteral("tcp"), QStringLiteral("ws"), QStringLiteral("grpc"),
         QStringLiteral("xhttp"), QStringLiteral("httpupgrade"), QStringLiteral("kcp"),
         QStringLiteral("quic")},
        {QStringLiteral("none"), QStringLiteral("tls"), QStringLiteral("reality")},
        {QStringLiteral("vision"), QStringLiteral("dns"), QStringLiteral("routing"),
         QStringLiteral("proxy-chain"), QStringLiteral("stats-service")},
        false,
        true
    };
}

CoreCapability singBox(bool singBoxLx = false)
{
    QStringList protocols{
        QStringLiteral("vless"), QStringLiteral("vmess"), QStringLiteral("trojan"),
        QStringLiteral("shadowsocks"), QStringLiteral("socks"), QStringLiteral("http"),
        QStringLiteral("hysteria2"), QStringLiteral("tuic"), QStringLiteral("anytls"),
        QStringLiteral("shadowtls"), QStringLiteral("naive"), QStringLiteral("wireguard"),
        QStringLiteral("ssh")
    };
    QStringList transports{
        QStringLiteral("tcp"), QStringLiteral("ws"), QStringLiteral("grpc"),
        QStringLiteral("httpupgrade")
    };
    QStringList features{
        QStringLiteral("dns"), QStringLiteral("routing"), QStringLiteral("proxy-chain"),
        QStringLiteral("tun"), QStringLiteral("wireguard-endpoint"), QStringLiteral("clash-api")
    };

    // These capabilities are not part of the generic upstream sing-box
    // contract. They are exposed only when CoreDeck explicitly selects the
    // dedicated sing-box-lx runtime; the installed binary still needs native
    // validation before a configuration can run.
    if (singBoxLx) {
        protocols.append(QStringLiteral("masque"));
        transports.append(QStringLiteral("xhttp"));
        features.append({
            QStringLiteral("masque"), QStringLiteral("amneziawg"),
            QStringLiteral("xhttp"), QStringLiteral("reality-hybrid-keyshare"),
            QStringLiteral("trusttunnel")
        });
    }

    return {
        CoreType::SingBox,
        singBoxLx ? QStringLiteral("sing-box-lx") : QStringLiteral("sing-box"),
        singBoxLx ? QStringLiteral("sing-box-lx") : QStringLiteral("sing-box"),
        protocols,
        transports,
        {QStringLiteral("none"), QStringLiteral("tls"), QStringLiteral("reality")},
        features,
        false,
        true
    };
}

CoreCapability tor()
{
    return {
        CoreType::Tor,
        QStringLiteral("tor"),
        QStringLiteral("Tor"),
        {QStringLiteral("tor")},
        {QStringLiteral("obfs4"), QStringLiteral("snowflake"), QStringLiteral("webtunnel"), QStringLiteral("meek_lite"),
         QStringLiteral("conjure"), QStringLiteral("dnstt")},
        {},
        {QStringLiteral("bridge-management"), QStringLiteral("bridge-scanning"),
         QStringLiteral("control-port"), QStringLiteral("new-identity"), QStringLiteral("socks5")},
        true,
        true
    };
}

CoreCapability concord()
{
    return {
        CoreType::Concord,
        QStringLiteral("concord"),
        QStringLiteral("Concord"),
        {QStringLiteral("shadowsocks"), QStringLiteral("shadowsocksr"), QStringLiteral("vmess"),
         QStringLiteral("vless"), QStringLiteral("trojan"), QStringLiteral("anytls"),
         QStringLiteral("snell"), QStringLiteral("hysteria"), QStringLiteral("hysteria2"),
         QStringLiteral("tuic"), QStringLiteral("shadowquic"), QStringLiteral("mieru"),
         QStringLiteral("wireguard"), QStringLiteral("openvpn"), QStringLiteral("tailscale"),
         QStringLiteral("naive"), QStringLiteral("ssh"), QStringLiteral("socks"), QStringLiteral("http")},
        {QStringLiteral("ws"), QStringLiteral("grpc"), QStringLiteral("httpupgrade"),
         QStringLiteral("xhttp"), QStringLiteral("http/2"), QStringLiteral("shadowtls")},
        {QStringLiteral("tls"), QStringLiteral("reality")},
        {QStringLiteral("clash-yaml"), QStringLiteral("rules"), QStringLiteral("proxy-groups"),
         QStringLiteral("providers"), QStringLiteral("tun"), QStringLiteral("json-rpc")},
        false,
        true
    };
}

CoreCapability external()
{
    return {
        CoreType::External,
        QStringLiteral("external"),
        QStringLiteral("External core"),
        {},
        {},
        {},
        {},
        false,
        false
    };
}

bool contains(const QStringList& values, const QString& value)
{
    return std::any_of(values.cbegin(), values.cend(), [&value](const QString& candidate) {
        return candidate.compare(value, Qt::CaseInsensitive) == 0;
    });
}

} // namespace

QVector<CoreCapability> CoreCapabilityRegistry::all()
{
    return {xray(), singBox(), concord(), tor(), external()};
}

CoreCapability CoreCapabilityRegistry::forSingBoxRuntime(bool useSingBoxLx)
{
    return singBox(useSingBoxLx);
}

CoreCapability CoreCapabilityRegistry::forCore(CoreType type)
{
    switch (type) {
    case CoreType::Xray: return xray();
    case CoreType::SingBox: return singBox(false);
    case CoreType::Tor: return tor();
    case CoreType::Concord: return concord();
    case CoreType::External: return external();
    }
    return external();
}

QString CoreCapabilityRegistry::normalizeProtocol(const QString& protocol)
{
    const QString value = protocol.trimmed().toLower();
    if (value == QStringLiteral("ss")) return QStringLiteral("shadowsocks");
    if (value == QStringLiteral("hy2") || value == QStringLiteral("hysteria"))
        return QStringLiteral("hysteria2");
    if (value == QStringLiteral("socks5") || value == QStringLiteral("socks5h"))
        return QStringLiteral("socks");
    if (value == QStringLiteral("naive+https") || value == QStringLiteral("naive+quic"))
        return QStringLiteral("naive");
    return value;
}

QString CoreCapabilityRegistry::normalizeTransport(const QString& transport)
{
    const QString value = transport.trimmed().toLower();
    if (value == QStringLiteral("websocket")) return QStringLiteral("ws");
    if (value == QStringLiteral("http/2") || value == QStringLiteral("h2"))
        return QStringLiteral("http");
    if (value == QStringLiteral("xhttp") || value == QStringLiteral("splithttp"))
        return QStringLiteral("xhttp");
    return value;
}

bool CoreCapabilityRegistry::supportsProtocol(CoreType core, const QString& protocol)
{
    const auto capability = forCore(core);
    return capability.capabilitiesKnown &&
        contains(capability.protocols, normalizeProtocol(protocol));
}

bool CoreCapabilityRegistry::supportsTransport(CoreType core, const QString& transport)
{
    const auto capability = forCore(core);
    return capability.capabilitiesKnown &&
        contains(capability.transports, normalizeTransport(transport));
}

bool CoreCapabilityRegistry::supportsSecurityMode(CoreType core, const QString& mode)
{
    const auto capability = forCore(core);
    return capability.capabilitiesKnown && contains(capability.securityModes, mode.trimmed());
}

bool CoreCapabilityRegistry::supportsFeature(CoreType core, const QString& feature)
{
    const auto capability = forCore(core);
    return capability.capabilitiesKnown && contains(capability.features, feature.trimmed());
}

QList<CoreType> CoreCapabilityRegistry::coresForProtocol(const QString& protocol)
{
    QList<CoreType> result;
    for (const auto& capability : all()) {
        if (capability.capabilitiesKnown &&
            contains(capability.protocols, normalizeProtocol(protocol)))
            result.append(capability.type);
    }
    return result;
}

} // namespace coredeck
