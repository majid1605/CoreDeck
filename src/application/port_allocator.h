#pragma once
#include "domain/instance.h"
#include <optional>
#include <QSet>

namespace coredeck {
struct PortPair {
    quint16 socks{0};
    quint16 http{0};
    quint16 api{0};
};
class PortAllocator final {
public:
    [[nodiscard]] std::optional<PortPair> findAvailable(
        const QList<Instance>& instances, quint16 firstCandidate = 10808) const;
    [[nodiscard]] bool canReserveSpecific(const PortPair& ports, const QList<Instance>& instances,
                                          const QUuid& ignoredInstanceId = {}) const;
    [[nodiscard]] bool reserveSpecific(const PortPair& ports, const QList<Instance>& instances,
                                       const QUuid& ignoredInstanceId = {}) const;
    
    [[nodiscard]] static quint16 allocate();
    static void release(quint16 port);
private:
    static QSet<quint16> usedPorts_;
    static quint16 findFreePort(quint16 start = 10808);
};
} // namespace coredeck
