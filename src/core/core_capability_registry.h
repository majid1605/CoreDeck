#pragma once

#include "domain/instance.h"
#include <QList>
#include <QStringList>
#include <QVector>

namespace coredeck {

struct CoreCapability {
    CoreType type{CoreType::External};
    QString id;
    QString displayName;
    QStringList protocols;
    QStringList transports;
    QStringList securityModes;
    QStringList features;
    bool runtimeService{false};
    bool capabilitiesKnown{true};
};

class CoreCapabilityRegistry final {
public:
    [[nodiscard]] static QVector<CoreCapability> all();
    [[nodiscard]] static CoreCapability forCore(CoreType type);
    [[nodiscard]] static CoreCapability forSingBoxRuntime(bool useSingBoxLx);
    [[nodiscard]] static QString normalizeProtocol(const QString& protocol);
    [[nodiscard]] static QString normalizeTransport(const QString& transport);
    [[nodiscard]] static bool supportsProtocol(CoreType core, const QString& protocol);
    [[nodiscard]] static bool supportsTransport(CoreType core, const QString& transport);
    [[nodiscard]] static bool supportsSecurityMode(CoreType core, const QString& mode);
    [[nodiscard]] static bool supportsFeature(CoreType core, const QString& feature);
    [[nodiscard]] static QList<CoreType> coresForProtocol(const QString& protocol);
};

} // namespace coredeck
