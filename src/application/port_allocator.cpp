#include "application/port_allocator.h"
#include <QHostAddress>
#include <QTcpServer>
#include <QSet>

namespace coredeck {
std::optional<PortPair> PortAllocator::findAvailable(
    const QList<Instance>& instances, quint16 firstCandidate) const {
    QSet<quint16> occupied;
    for (const auto& instance : instances) {
        occupied.insert(instance.socksPort);
        occupied.insert(instance.httpPort);
    }
    const quint32 start = qMax<quint32>(1, firstCandidate);
    for (quint32 candidate = start; candidate < 65535; candidate += 2) {
        const auto socks = static_cast<quint16>(candidate);
        const auto http = static_cast<quint16>(candidate + 1);
        if (occupied.contains(socks) || occupied.contains(http)) continue;
        QTcpServer socksProbe;
        if (!socksProbe.listen(QHostAddress::LocalHost, socks)) continue;
        QTcpServer httpProbe;
        if (!httpProbe.listen(QHostAddress::LocalHost, http)) continue;
        socksProbe.close();
        httpProbe.close();
        return PortPair{socks, http};
    }
    return std::nullopt;
}
} // namespace coredeck
