#pragma once
#include <QUuid>
#include <QList>
#include <QString>
namespace coredeck {
enum class CoreType { Xray, SingBox, External };
enum class InstanceState { Stopped, Starting, Running, Stopping, Failed };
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
    QString dnsJson{QStringLiteral(R"({"servers":["1.1.1.1","8.8.8.8"]})")};
    QString routingRulesJson{QStringLiteral("[]")};
    [[nodiscard]] bool hasValidIdentity() const noexcept { return !id.isNull()&&!name.trimmed().isEmpty(); }
};
inline QString coreTypeName(CoreType type){switch(type){case CoreType::Xray:return QStringLiteral("Xray");case CoreType::SingBox:return QStringLiteral("sing-box");case CoreType::External:return QStringLiteral("External (Xray-compatible)");}return QStringLiteral("Unknown");}
inline QString instanceStateName(InstanceState state){switch(state){case InstanceState::Stopped:return QStringLiteral("Stopped");case InstanceState::Starting:return QStringLiteral("Starting");case InstanceState::Running:return QStringLiteral("Running");case InstanceState::Stopping:return QStringLiteral("Stopping");case InstanceState::Failed:return QStringLiteral("Failed");}return QStringLiteral("Unknown");}
} // namespace coredeck
