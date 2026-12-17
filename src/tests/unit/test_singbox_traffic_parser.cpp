#include "core/singbox_traffic_parser.h"

#include <QtTest>

class SingBoxTrafficParserTests final : public QObject {
    Q_OBJECT
private slots:
    void parsesUploadAndDownloadDeltas() {
        const auto sample = coredeck::parseSingBoxTrafficSample(R"({"up":1234,"down":5678})");
        QVERIFY(sample.valid);
        QCOMPARE(sample.upload, quint64(1234));
        QCOMPARE(sample.download, quint64(5678));
    }

    void rejectsMalformedOrIncompleteSamples() {
        QVERIFY(!coredeck::parseSingBoxTrafficSample("{").valid);
        QVERIFY(!coredeck::parseSingBoxTrafficSample(R"({"up":10})").valid);
        QVERIFY(!coredeck::parseSingBoxTrafficSample(R"({"up":"10","down":20})").valid);
        QVERIFY(!coredeck::parseSingBoxTrafficSample(R"({"up":-1,"down":20})").valid);
    }

    void rejectsFractionalAndOutOfRangeCounters() {
        QVERIFY(!coredeck::parseSingBoxTrafficSample(R"({"up":1.5,"down":2})").valid);
        QVERIFY(!coredeck::parseSingBoxTrafficSample(R"({"up":9223372036854775808,"down":0})").valid);
    }

    void acceptsZeroTraffic() {
        const auto sample = coredeck::parseSingBoxTrafficSample(R"({"up":0,"down":0})");
        QVERIFY(sample.valid);
        QCOMPARE(sample.upload, quint64(0));
        QCOMPARE(sample.download, quint64(0));
    }
};

QTEST_GUILESS_MAIN(SingBoxTrafficParserTests)
#include "test_singbox_traffic_parser.moc"
