#pragma once
#include "domain/instance.h"
#include "domain/profile.h"
#include <QJsonDocument>
namespace coredeck {
struct SingBoxConfigBuildResult {
    bool ok{false};
    QJsonDocument document;
    QString error;
};
class SingBoxConfigBuilder final {
public:
    [[nodiscard]] SingBoxConfigBuildResult build(const Instance& instance,const Server& server,const QString& apiSecret = {}) const;
    [[nodiscard]] SingBoxConfigBuildResult build(const Instance& instance,const QList<Server>& chain,const QString& apiSecret = {}) const;
};
} // namespace coredeck
