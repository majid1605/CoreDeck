#pragma once
#include <QUuid>
#include <QList>
#include <QString>
namespace coredeck {
enum class CoreType { Xray, SingBox, External, Tor, Concord };
enum class InstanceState { Stopped, Starting, Running, Stopping, Failed };
enum class LogLevel { Debug, Info, Warning, Error };
struct Instance {
    QUuid id{QUuid::createUuid()};
    QString name;
    CoreType coreType{CoreType::Xray};
    quint16 socksPort{10808};
    quint16 httpPort{10809};
    InstanceState state{InstanceState::Stopped};
    QUuid profileId;
    QUuid serverId;
    QList<QUuid> chainServerIds;
    bool autoStart{false};
    // When true, this Instance routes through the managed Cloudflare WARP MASQUE hop.
    bool warpEnabled{false};
    LogLevel logLevel{LogLevel::Info};
    QString rawConfig{};
    QString dnsJson{QStringLiteral(R"({"servers":["1.1.1.1","8.8.8.8"]})")};
    QString routingRulesJson{QStringLiteral("[]")};
    QString optionsJson{QStringLiteral("{}")};
    [[nodiscard]] bool hasValidIdentity() const noexcept { return !id.isNull()&&!name.trimmed().isEmpty(); }
};
inline QString coreTypeName(CoreType type){switch(type){case CoreType::Xray:return QStringLiteral("Xray");case CoreType::SingBox:return QStringLiteral("sing-box");case CoreType::External:return QStringLiteral("External");case CoreType::Tor:return QStringLiteral("Tor");case CoreType::Concord:return QStringLiteral("Concord");}return QStringLiteral("Unknown");}
inline QString instanceStateName(InstanceState state){switch(state){case InstanceState::Stopped:return QStringLiteral("Stopped");case InstanceState::Starting:return QStringLiteral("Starting");case InstanceState::Running:return QStringLiteral("Running");case InstanceState::Stopping:return QStringLiteral("Stopping");case InstanceState::Failed:return QStringLiteral("Failed");}return QStringLiteral("Unknown");}
} // namespace coredeck
