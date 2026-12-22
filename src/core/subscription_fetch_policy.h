#pragma once

#include <QHostAddress>
#include <QString>
#include <QUrl>

namespace coredeck {

// Limits for downloading a subscription document.
inline constexpr int kSubscriptionTransferTimeoutMs = 20000;
inline constexpr qint64 kSubscriptionMaxBytes = 8 * 1024 * 1024;
inline constexpr int kSubscriptionMaxRedirects = 5;

// Returns an empty string when the URL may be fetched, otherwise a
// user-facing reason. Only literal IP addresses and "localhost" are checked
// here (no DNS lookup); loopback, link-local and unspecified targets are
// refused so a subscription cannot be used to probe local services such as
// a running core's API or a cloud metadata endpoint.
inline QString validateSubscriptionUrl(const QUrl& url) {
    if (!url.isValid() || url.host().isEmpty())
        return QStringLiteral("Subscription URL is not valid.");
    const QString scheme = url.scheme().toLower();
    if (scheme != QStringLiteral("http") && scheme != QStringLiteral("https"))
        return QStringLiteral("Subscription URL must use http or https.");
    const QString host = url.host().trimmed();
    if (host.compare(QStringLiteral("localhost"), Qt::CaseInsensitive) == 0 ||
        host.endsWith(QStringLiteral(".localhost"), Qt::CaseInsensitive))
        return QStringLiteral("Subscription URL must not point to this computer.");
    QHostAddress address;
    if (address.setAddress(host) &&
        (address.isLoopback() || address.isLinkLocal() || address.isNull() ||
         address == QHostAddress(QHostAddress::AnyIPv4) || address == QHostAddress(QHostAddress::AnyIPv6)))
        return QStringLiteral("Subscription URL must not point to a local or link-local address.");
    return {};
}

} // namespace coredeck
