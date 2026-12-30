#pragma once

#include <QHostAddress>
#include <QString>
#include <QUrl>

namespace coredeck {

// Limits for downloading a subscription document.
inline constexpr int kSubscriptionTransferTimeoutMs = 20000;
inline constexpr qint64 kSubscriptionMaxBytes = 8 * 1024 * 1024;
inline constexpr int kSubscriptionMaxRedirects = 5;

// True for destinations a subscription download must never reach: loopback,
// link-local, RFC1918 private ranges, Carrier-Grade NAT (100.64/10), the
// unspecified range, multicast/broadcast, and IPv4-mapped IPv6 equivalents.
[[nodiscard]] inline bool isBlockedSubscriptionAddress(const QHostAddress& address) {
    if (address.isNull() || address.isLoopback() || address.isLinkLocal() ||
        address.isMulticast() || address == QHostAddress(QHostAddress::AnyIPv4) ||
        address == QHostAddress(QHostAddress::AnyIPv6))
        return true;

    bool isIpv4 = false;
    const quint32 raw = address.toIPv4Address(&isIpv4);

    if (!isIpv4) {
        const QHostAddress uniqueLocal(QStringLiteral("fc00::"));
        return address.isInSubnet(uniqueLocal, 7);
    }

    const struct { quint32 network; int bits; } blocks[] = {
        {0x00000000u,  8},  // 0.0.0.0/8
        {0x0a000000u,  8},  // 10/8
        {0x64400000u, 10},  // 100.64/10 Carrier-Grade NAT
        {0x7f000000u,  8},  // 127/8
        {0xa9fe0000u, 16},  // 169.254/16
        {0xac100000u, 12},  // 172.16/12
        {0xc0a80000u, 16},  // 192.168/16
        {0xe0000000u,  4},  // 224/4 multicast
    };
    for (const auto& block : blocks) {
        const quint32 mask = 0xffffffffu << (32 - block.bits);
        if ((raw & mask) == (block.network & mask)) return true;
    }
    return raw == 0xffffffffu;
}

// Returns an empty string when the URL may be fetched, otherwise a
// user-facing reason. DNS hostnames are not resolved here; only literal IP
// addresses and localhost-style names are inspected.
inline QString validateSubscriptionUrl(const QUrl& url, bool allowInsecureHttp = false) {
    if (!url.isValid() || url.host().isEmpty())
        return QStringLiteral("Subscription URL is not valid.");
    const QString scheme = url.scheme().toLower();
    if (scheme != QStringLiteral("http") && scheme != QStringLiteral("https"))
        return QStringLiteral("Subscription URL must use http or https.");
    if (scheme == QStringLiteral("http") && !allowInsecureHttp)
        return QStringLiteral(
            "Subscription URL must use https. The entire server list and the subscription "
            "token are sent in clear text over http; turn on \"Allow insecure subscription "
            "URLs\" in Settings only if you accept that risk.");
    const QString host = url.host().trimmed();
    if (host.compare(QStringLiteral("localhost"), Qt::CaseInsensitive) == 0 ||
        host.endsWith(QStringLiteral(".localhost"), Qt::CaseInsensitive))
        return QStringLiteral("Subscription URL must not point to this computer.");
    QHostAddress address;
    if (!address.setAddress(host))
        return {};
    if (isBlockedSubscriptionAddress(address))
        return QStringLiteral("Subscription URL must not point to a local, private, or link-local address.");
    return {};
}


inline QString validateSubscriptionRedirectTarget(const QUrl& baseUrl, const QUrl& redirectTarget,
                                                  bool allowInsecureHttp = false) {
    if (redirectTarget.isEmpty())
        return QStringLiteral("Subscription server returned a redirect without a valid Location target.");
    const QUrl resolved = baseUrl.resolved(redirectTarget);
    const QString error = validateSubscriptionUrl(resolved, allowInsecureHttp);
    if (!error.isEmpty())
        return QStringLiteral("Subscription redirect target is not allowed: %1").arg(error);
    return {};
}

} // namespace coredeck
