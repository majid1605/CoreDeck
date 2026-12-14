#include "runtime/tor_control_client.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>

using namespace coredeck;

class TorControlClientTest final : public QObject {
    Q_OBJECT
private:
    bool prepareInstanceDirectory(QTemporaryDir& directory, quint16 port) {
        if (!directory.isValid()) return false;
        QDir().mkpath(directory.filePath(QStringLiteral("tor-data")));
        QFile cookie(directory.filePath(QStringLiteral("tor-data/control_auth_cookie")));
        if (!cookie.open(QIODevice::WriteOnly)) return false;
        if (cookie.write(QByteArray(32, 'x')) != 32) return false;
        cookie.close();
        QFile portFile(directory.filePath(QStringLiteral("control-port")));
        if (!portFile.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
        portFile.write(QStringLiteral("PORT=127.0.0.1:%1\n").arg(port).toUtf8());
        portFile.flush();\n        portFile.close();\n        return true;
    }

private slots:
    void authenticatesAndRequestsNewIdentity() {
        QTemporaryDir directory;
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        QVERIFY(prepareInstanceDirectory(directory, server.serverPort()));

        QSignalSpy finishedSpy(nullptr, nullptr);
        TorControlClient client;
        QSignalSpy spy(&client, &TorControlClient::finished);
        connect(&server, &QTcpServer::newConnection, this, [&] {
            QTcpSocket* peer = server.nextPendingConnection();
            connect(peer, &QTcpSocket::readyRead, peer, [peer] {
                const QByteArray command = peer->readAll();
                if (command.startsWith("AUTHENTICATE "))
                    peer->write(QByteArrayLiteral("250 OK\r\n"));
                else if (command.startsWith("SIGNAL NEWNYM"))
                    peer->write(QByteArrayLiteral("250 OK\r\n"));
            });
        });

        client.requestNewIdentity(directory.path());
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 1, 5000);
        QVERIFY(spy.first().at(0).toBool());
        QVERIFY(spy.first().at(1).toString().contains(QStringLiteral("NEWNYM")));
    }

    void readsTorTrafficCounters() {
        QTemporaryDir directory;
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        QVERIFY(prepareInstanceDirectory(directory, server.serverPort()));

        TorControlClient client;
        QSignalSpy spy(&client, &TorControlClient::trafficStatsReceived);
        connect(&server, &QTcpServer::newConnection, this, [&] {
            QTcpSocket* peer = server.nextPendingConnection();
            connect(peer, &QTcpSocket::readyRead, peer, [peer] {
                const QByteArray command = peer->readAll();
                if (command.startsWith("AUTHENTICATE "))
                    peer->write(QByteArrayLiteral("250 OK\r\n"));
                else if (command.startsWith("GETINFO traffic/read"))
                    peer->write(QByteArrayLiteral("250-traffic/read=12345\r\n250 traffic/written=6789\r\n"));
            });
        });

        client.requestTrafficStats(directory.path());
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 1, 5000);
        QCOMPARE(spy.first().at(0).toULongLong(), quint64(12345));
        QCOMPARE(spy.first().at(1).toULongLong(), quint64(6789));
    }
};

QTEST_MAIN(TorControlClientTest)
#include "test_tor_control_client.moc"
