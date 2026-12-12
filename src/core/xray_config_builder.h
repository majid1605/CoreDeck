#pragma once
#include "domain/instance.h"
#include "domain/profile.h"
#include <QJsonDocument>

namespace coredeck {
struct XrayConfigBuildResult {
    bool ok{false};
    QJsonDocument document;
    QString error;
};
class XrayConfigBuilder final {
public:
    [[nodiscard]] XrayConfigBuildResult build(const Instance& instance, const Server& server) const;
    [[nodiscard]] XrayConfigBuildResult build(const Instance& instance, const QList<Server>& chain) const;
};
} // namespace coredeck
