#include "runtime/tor_exit_check.h"

#include <QtTest>

using namespace coredeck;

class TorExitCheckTests final : public QObject {
    Q_OBJECT
private slots:
    void acceptsVerifiedTorExit() {
        const auto result = TorExitCheck::parseResponse(
            QByteArrayLiteral("{\"IsTor\":true,\"IP\":\"198.51.100.10\"}"));
        QVERIFY(result.verified);
        QCOMPARE(result.exitIp, QStringLiteral("198.51.100.10"));
        QVERIFY(result.error.isEmpty());
    }

    void rejectsNonTorExit() {
        const auto result = TorExitCheck::parseResponse(
            QByteArrayLiteral("{\"IsTor\":false,\"IP\":\"198.51.100.10\"}"));
        QVERIFY(!result.verified);
        QCOMPARE(result.exitIp, QStringLiteral("198.51.100.10"));
        QVERIFY(result.error.contains(QStringLiteral("does not identify")));
    }

    void rejectsInvalidAddress() {
        const auto result = TorExitCheck::parseResponse(
            QByteArrayLiteral("{\"IsTor\":true,\"IP\":\"not-an-ip\"}"));
        QVERIFY(!result.verified);
        QVERIFY(result.error.contains(QStringLiteral("valid exit IP")));
    }

    void rejectsMalformedResponse() {
        const auto result = TorExitCheck::parseResponse(QByteArrayLiteral("not json"));
        QVERIFY(!result.verified);
        QVERIFY(result.error.contains(QStringLiteral("invalid JSON")));
    }
};

QTEST_GUILESS_MAIN(TorExitCheckTests)
#include "test_tor_exit_check.moc"
