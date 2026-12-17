#include "application/port_allocator.h"
#include <QHostAddress>
#include <QTcpServer>
#include <QSet>

namespace coredeck {
QSet<quint16> PortAllocator::usedPorts_;

quint16 PortAllocator::findFreePort(quint16 start) {
    for (quint32 candidate = start; candidate <= 65535; ++candidate) {
        const auto port = static_cast<quint16>(candidate);
        if (usedPorts_.contains(port)) continue;
        QTcpServer probe;
        if (!probe.listen(QHostAddress::LocalHost, port)) continue;
        probe.close();
        usedPorts_.insert(port);
        return port;
    }
    return 0;
}

std::optional<PortPair> PortAllocator::findAvailable(
    const QList<Instance>& instances, quint16 firstCandidate) const {
    QSet<quint16> occupied = usedPorts_;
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
        usedPorts_.insert(socks);
        usedPorts_.insert(http);
        usedPorts_.insert(api);
        return PortPair{socks, http, api};
    }
    return std::nullopt;
}

bool PortAllocator::canReserveSpecific(const PortPair& ports, const QList<Instance>& instances,
                                         const QUuid& ignoredInstanceId) const {
    if (ports.socks == 0 || ports.socks > 45535 || ports.http == 0
        || ports.socks == ports.http || ports.api == ports.http
        || ports.api != static_cast<quint16>(ports.socks + 20000))
        return false;

    QSet<quint16> occupied = usedPorts_;
    const Instance* ignored = nullptr;
    for (const auto& instance : instances) {
        if (instance.id == ignoredInstanceId) {
            ignored = &instance;
            continue;
        }
        occupied.insert(instance.socksPort);
        occupied.insert(instance.httpPort);
        if (instance.socksPort > 0 && instance.socksPort <= 45535)
            occupied.insert(static_cast<quint16>(instance.socksPort + 20000));
    }

    // Existing reservations owned by the Instance being edited are not conflicts.
    // Remove them from the snapshot before checking, including ports that remain
    // unchanged while only the other proxy port is being edited.
    if (ignored) {
        occupied.remove(ignored->socksPort);
        occupied.remove(ignored->httpPort);
        if (ignored->socksPort > 0 && ignored->socksPort <= 45535)
            occupied.remove(static_cast<quint16>(ignored->socksPort + 20000));
    }
    if (occupied.contains(ports.socks) || occupied.contains(ports.http) || occupied.contains(ports.api))
        return false;

    const auto probe = [](quint16 port) {
        QTcpServer server;
        return server.listen(QHostAddress::LocalHost, port);
    };
    return probe(ports.socks) && probe(ports.http) && probe(ports.api);
}

bool PortAllocator::reserveSpecific(const PortPair& ports, const QList<Instance>& instances,
                                    const QUuid& ignoredInstanceId) const {
    if (!canReserveSpecific(ports, instances, ignoredInstanceId))
        return false;

    for (const auto& instance : instances) {
        if (instance.id != ignoredInstanceId) continue;
        usedPorts_.remove(instance.socksPort);
        usedPorts_.remove(instance.httpPort);
        if (instance.socksPort > 0 && instance.socksPort <= 45535)
            usedPorts_.remove(static_cast<quint16>(instance.socksPort + 20000));
        break;
    }
    usedPorts_.insert(ports.socks);
    usedPorts_.insert(ports.http);
    usedPorts_.insert(ports.api);
    return true;
}

quint16 PortAllocator::allocate() {
    return findFreePort(10808);
}

void PortAllocator::release(quint16 port) {
    if (port > 0) {
        usedPorts_.remove(port);
    }
}
} // namespace coredeck
