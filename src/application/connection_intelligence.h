#pragma once

#include "domain/profile.h"

#include <QDateTime>
#include <QHash>
#include <QVector>

namespace coredeck {

struct RankedServer {
    Server server;
    double score{0.0};
    QString explanation;
};

class ConnectionIntelligence final {
public:
    static QString networkFingerprint();
    // Only recent, successful end-to-end tunnel tests are eligible.
    static QVector<RankedServer> rankServers(const QList<Server>& servers,
                                             const QDateTime& nowUtc = QDateTime::currentDateTimeUtc(),
                                             int maximumAgeMinutes = 60,
                                             const QHash<QUuid, QList<ServerTestHistory>>& history = {});
};

} // namespace coredeck
