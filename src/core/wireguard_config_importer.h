#pragma once

#include "domain/profile.h"

#include <QList>
#include <QString>
#include <QStringList>

namespace coredeck {

struct WireGuardConfigImportResult {
    QList<Server> servers;
    QStringList warnings;
    QString error;
    [[nodiscard]] bool ok() const { return error.isEmpty() && !servers.isEmpty(); }
};

class WireGuardConfigImporter final {
public:
    // awgVersion must be empty for standard WireGuard, or exactly "2.0"/"3.x"
    // when importing an AmneziaWG configuration.
    static WireGuardConfigImportResult parse(const QString& content,
                                             const QString& sourceName,
                                             const QString& awgVersion);
};

} // namespace coredeck
