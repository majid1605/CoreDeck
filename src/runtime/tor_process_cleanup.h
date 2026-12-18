#pragma once

#include <QStringList>

namespace coredeck {

class TorProcessCleanup final {
public:
    // Stop only processes whose resolved executable path exactly matches one of
    // the supplied CoreDeck-managed binaries. Unrelated Tor installations are untouched.
    [[nodiscard]] static QStringList terminateMatchingExecutables(
        const QStringList& executablePaths, int gracefulTimeoutMs = 1200);
};

} // namespace coredeck
