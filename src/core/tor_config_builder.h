#pragma once

#include "domain/instance.h"

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace coredeck {

struct TorConfigBuildResult {
    bool ok{false};
    QString torrc;
    QString error;
    QStringList warnings;
};

class TorConfigBuilder final {
public:
    [[nodiscard]] TorConfigBuildResult build(
        const Instance& instance,
        const QString& dataDirectory,
        const QString& controlPortFile) const;

    [[nodiscard]] static QStringList bridgeLines(const QString& optionsJson, QString* error = nullptr);
};

} // namespace coredeck
