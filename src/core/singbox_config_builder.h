#pragma once
#include "core/singbox_runtime_info.h"
#include "domain/instance.h"
#include "domain/profile.h"
#include <QJsonDocument>
#include <functional>
namespace coredeck {
struct SingBoxConfigBuildResult {
    bool ok{false};
    QJsonDocument document;
    QString error;
};
class SingBoxConfigBuilder final {
public:
    using RuntimeProbe = std::function<SingBoxRuntimeInfo()>;
    explicit SingBoxConfigBuilder(RuntimeProbe runtimeProbe = {});
    [[nodiscard]] SingBoxConfigBuildResult build(const Instance& instance,const Server& server,const QString& apiSecret = {}) const;
    [[nodiscard]] SingBoxConfigBuildResult build(const Instance& instance,const QList<Server>& chain,const QString& apiSecret = {}) const;

private:
    RuntimeProbe runtimeProbe_;
};
} // namespace coredeck
