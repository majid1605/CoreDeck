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
        if(instance.socksPort<=45535)occupied.insert(static_cast<quint16>(instance.socksPort+20000));
    }
    const quint32 start = qMax<quint32>(1, firstCandidate);
    for (quint32 candidate = start; candidate <= 45535; candidate += 2) {
        const auto socks = static_cast<quint16>(candidate);
        const auto http = static_cast<quint16>(candidate + 1);
        const auto api = static_cast<quint16>(candidate + 20000);
        if (occupied.contains(socks) || occupied.contains(http) || occupied.contains(api)) continue;
        QTcpServer socksProbe;
        if (!socksProbe.listen(QHostAddress::LocalHost, socks)) continue;
        QTcpServer httpProbe;
        if (!httpProbe.listen(QHostAddress::LocalHost, http)) continue;
        QTcpServer apiProbe;
        if (!apiProbe.listen(QHostAddress::LocalHost, api)) continue;
        socksProbe.close();
        httpProbe.close();
        apiProbe.close();
        return PortPair{socks, http, api};
    }
    return std::nullopt;
}
} // namespace coredeck
