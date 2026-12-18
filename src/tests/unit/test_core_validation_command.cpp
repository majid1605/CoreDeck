#include "core/core_validation_command.h"

#include <QtTest>

class CoreValidationCommandTests final : public QObject {
    Q_OBJECT
private slots:
    void buildsXrayValidationArguments() {
        QCOMPARE(coredeck::coreValidationArguments(coredeck::CoreType::Xray, QStringLiteral("/tmp/xray.json")),
                 QStringList({QStringLiteral("run"), QStringLiteral("-test"),
                              QStringLiteral("-config"), QStringLiteral("/tmp/xray.json")}));
    }

    void buildsSingBoxValidationArguments() {
        QCOMPARE(coredeck::coreValidationArguments(coredeck::CoreType::SingBox, QStringLiteral("/tmp/sing-box.json")),
                 QStringList({QStringLiteral("check"), QStringLiteral("-c"),
                              QStringLiteral("/tmp/sing-box.json")}));
    }

    void buildsConcordClashYamlValidationArguments() {
        QCOMPARE(coredeck::coreValidationArguments(coredeck::CoreType::Concord, QStringLiteral("/tmp/clash.yaml")),
                 QStringList({QStringLiteral("-t"), QStringLiteral("-c"),
                              QStringLiteral("/tmp/clash.yaml")}));
    }

    void isolatesConcordValidationHomeWhenProvided() {
        QCOMPARE(coredeck::coreValidationArguments(coredeck::CoreType::Concord,
                     QStringLiteral("/tmp/clash.yaml"), QStringLiteral("/tmp/concord-home")),
                 QStringList({QStringLiteral("-d"), QStringLiteral("/tmp/concord-home"),
                              QStringLiteral("-t"), QStringLiteral("-c"),
                              QStringLiteral("/tmp/clash.yaml")}));
    }

    void rejectsUnconfiguredExternalCore() {
        QVERIFY(coredeck::coreValidationArguments(coredeck::CoreType::External, QStringLiteral("/tmp/external.json")).isEmpty());
    }
};

QTEST_GUILESS_MAIN(CoreValidationCommandTests)
#include "test_core_validation_command.moc"
