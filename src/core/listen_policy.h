#pragma once

#include <QHostAddress>
#include <QJsonObject>
#include <QString>

namespace coredeck {

// Local SOCKS/HTTP inbounds must not become an open proxy for the network.
// A listen address other than loopback is only allowed together with a
// username and password.
inline bool isLoopbackListenAddress(const QString& listen) {
    const QString value = listen.trimmed();
    if (value.isEmpty() || value.compare(QStringLiteral("localhost"), Qt::CaseInsensitive) == 0)
        return true;
    QHostAddress address;
    return address.setAddress(value) && address.isLoopback();
}

// Returns an empty string when the instance options are acceptable, otherwise
// a user-facing error message.
inline QString validateListenPolicy(const QJsonObject& options) {
    const QString listen = options.value(QStringLiteral("listen")).toString();
    if (isLoopbackListenAddress(listen)) return {};
    const QString user = options.value(QStringLiteral("user")).toString();
    const QString pass = options.value(QStringLiteral("pass")).toString();
    if (user.isEmpty() || pass.isEmpty())
        return QStringLiteral("Listening on %1 exposes the proxy to the network. "
                              "Set a username and password, or listen on 127.0.0.1.").arg(listen.trimmed());
    return {};
}

} // namespace coredeck
