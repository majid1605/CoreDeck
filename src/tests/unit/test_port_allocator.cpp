#include "application/port_allocator.h"
#include <QTcpServer>
#include <QTest>
using namespace coredeck;

class PortAllocatorTests final : public QObject {
    Q_OBJECT
private slots:
    void skipsPortsAlreadyAssignedToInstances() {
        PortAllocator allocator;
        Instance used; used.name = QStringLiteral("Existing");
        used.socksPort = 14000; used.httpPort = 14001;
        const auto result = allocator.findAvailable({used}, 14000);
        QVERIFY(result.has_value());
        QVERIFY(result->socks != 14000 && result->http != 14000);
        QVERIFY(result->socks != 14001 && result->http != 14001);
    }
    void skipsPortsAlreadyBoundByAnotherProcess() {
        QTcpServer occupied;
        quint16 busy = 0;
        // Bind a port inside the allocator's candidate range. Windows ephemeral
        // ports are normally above 49151 and would not exercise this branch.
        for (quint16 candidate = 40000; candidate <= 45534; candidate += 2) {
            if (occupied.listen(QHostAddress::LocalHost, candidate)) {
                busy = candidate;
                break;
            }
        }
        QVERIFY(busy != 0);
        PortAllocator allocator;
        const auto result = allocator.findAvailable({}, busy);
        QVERIFY(result.has_value());
        QVERIFY(result->socks != busy);
        QVERIFY(result->http != busy);
    }
    void reservesManualPortTriplesAndRejectsConflicts() {
        PortAllocator allocator;
        Instance existing;
        existing.id = QUuid::createUuid();
        const auto freePorts = allocator.findAvailable({}, 22000);
        QVERIFY(freePorts.has_value());
        existing.socksPort = freePorts->socks;
        existing.httpPort = freePorts->http;
        QVERIFY(allocator.reserveSpecific(*freePorts, {existing}, existing.id));
        QVERIFY(!allocator.reserveSpecific(*freePorts, {existing}, QUuid()));
        PortAllocator::release(freePorts->socks);
        PortAllocator::release(freePorts->http);
        PortAllocator::release(freePorts->api);

        const PortPair invalid{12000, 32000, 32000};
        QVERIFY(!allocator.reserveSpecific(invalid, {}, QUuid()));
    }

    void allowsChangingOnePortWithoutConflictingWithOwnReservation() {
        PortAllocator allocator;
        const auto initial = allocator.findAvailable({}, 24000);
        QVERIFY(initial.has_value());

        Instance own;
        own.id = QUuid::createUuid();
        own.socksPort = initial->socks;
        own.httpPort = initial->http;

        const PortPair changed{initial->socks, static_cast<quint16>(initial->http + 2), initial->api};
        QVERIFY(allocator.canReserveSpecific(changed, {own}, own.id));
        QVERIFY(allocator.reserveSpecific(changed, {own}, own.id));

        PortAllocator::release(changed.socks);
        PortAllocator::release(changed.http);
        PortAllocator::release(changed.api);
    }

    void returnsNullWhenNoCandidateCanBeRepresented() {
        PortAllocator allocator;
        QVERIFY(!allocator.findAvailable({}, 65535).has_value());
    }
};
QTEST_GUILESS_MAIN(PortAllocatorTests)
#include "test_port_allocator.moc"
