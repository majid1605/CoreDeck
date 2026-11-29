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
        QVERIFY(occupied.listen(QHostAddress::LocalHost, 0));
        const quint16 busy = occupied.serverPort();
        // Keep the search inside the allocator's valid SOCKS/HTTP/API range.
        // Windows ephemeral ports are normally above 49151, beyond that range.
        PortAllocator allocator;
        const auto result = allocator.findAvailable({}, 40000);
        QVERIFY(result.has_value());
        QVERIFY(result->socks != busy);
        QVERIFY(result->http != busy);
    }
    void returnsNullWhenNoCandidateCanBeRepresented() {
        PortAllocator allocator;
        QVERIFY(!allocator.findAvailable({}, 65535).has_value());
    }
};
QTEST_GUILESS_MAIN(PortAllocatorTests)
#include "test_port_allocator.moc"
