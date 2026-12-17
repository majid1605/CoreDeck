#pragma once

#include <QByteArray>
#include <QString>

namespace coredeck {

struct TorExitCheckResult {
    bool verified{false};
    QString exitIp;
    QString error;
};

class TorExitCheck final {
public:
    // Parse the official check.torproject.org/api/ip response obtained through
    // the local Tor SOCKS listener. A valid IP alone is insufficient: IsTor
    // must be true before CoreDeck reports a verified Tor connection.
    [[nodiscard]] static TorExitCheckResult parseResponse(const QByteArray& response);
};

} // namespace coredeck
