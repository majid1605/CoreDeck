#include "core/xray_adapter.h"
#include <QTest>
using namespace coredeck;

class XrayAdapterTests final : public QObject {
    Q_OBJECT
private slots:
    void exposesXrayCommandLine() {
        XrayAdapter adapter;
        QCOMPARE(adapter.type(), CoreType::Xray);
        QCOMPARE(adapter.argumentsForConfig(QStringLiteral("/tmp/config.json")),
            QStringList({QStringLiteral("run"), QStringLiteral("-c"), QStringLiteral("/tmp/config.json")}));
    }
    void acceptsMinimalOutboundConfiguration() {
        XrayAdapter adapter;
        const QByteArray json = R"({"outbounds":[{"protocol":"freedom","tag":"direct"}]})";
        const auto result = adapter.validateConfig(json);
        QVERIFY2(result.valid, qPrintable(result.error));
    }
    void rejectsMalformedJson() {
        XrayAdapter adapter;
        QVERIFY(!adapter.validateConfig("{").valid);
    }
    void rejectsMissingOutbounds() {
        XrayAdapter adapter;
        QVERIFY(!adapter.validateConfig(R"({"log":{"loglevel":"warning"}})").valid);
    }
    void rejectsEmptyOrMalformedOutboundList() {
        XrayAdapter adapter;
        QVERIFY(!adapter.validateConfig(R"({"outbounds":[]})").valid);
        QVERIFY(!adapter.validateConfig(R"({"outbounds":[{"tag":"direct"}]})").valid);
        QVERIFY(!adapter.validateConfig(R"({"outbounds":["freedom"]})").valid);
    }
};
QTEST_GUILESS_MAIN(XrayAdapterTests)
#include "test_xray_adapter.moc"
