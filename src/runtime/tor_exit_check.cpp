#include "runtime/tor_exit_check.h"

#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

namespace coredeck {

TorExitCheckResult TorExitCheck::parseResponse(const QByteArray& response) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(response, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return {false, {}, QStringLiteral("Tor exit-check endpoint returned invalid JSON.")};

    const QJsonObject object = document.object();
    const QString ip = object.value(QStringLiteral("IP")).toString().trimmed();
    QHostAddress address;
    if (ip.isEmpty() || !address.setAddress(ip))
        return {false, {}, QStringLiteral("Tor exit-check endpoint did not return a valid exit IP.")};
    if (!object.value(QStringLiteral("IsTor")).toBool())
        return {false, ip, QStringLiteral("SOCKS request reached an address that the Tor Project does not identify as a Tor exit.")};
    return {true, ip, {}};
}

} // namespace coredeck
