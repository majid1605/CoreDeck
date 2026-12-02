#include "core/external_core_adapter.h"

#include <QTest>

using namespace coredeck;

class ExternalCoreAdapterTests final : public QObject {
    Q_OBJECT
private slots:
    void identifiesExternalXrayCompatibleRuntime() {
        const ExternalCoreAdapter adapter(QStringLiteral("/usr/local/bin/custom-xray"),
            {QStringLiteral("run"), QStringLiteral("-c"), QStringLiteral("{config}")},
            {QStringLiteral("run"), QStringLiteral("-test"), QStringLiteral("-config"), QStringLiteral("{config}")});
        QCOMPARE(adapter.type(), CoreType::External);
        QCOMPARE(adapter.displayName(), QStringLiteral("External (Xray-compatible)"));
        QCOMPARE(adapter.executableName(), QStringLiteral("custom-xray"));
    }

    void expandsConfigPlaceholderWithoutShellReparsing() {
        const ExternalCoreAdapter adapter(QStringLiteral("/opt/custom core/custom-xray"),
            {QStringLiteral("run"), QStringLiteral("-c"), QStringLiteral("{config}")},
            {QStringLiteral("run"), QStringLiteral("-test"), QStringLiteral("-config"), QStringLiteral("{config}")});
        const QString config = QStringLiteral("/tmp/CoreDeck Instance/config.json");
        QCOMPARE(adapter.argumentsForConfig(config),
                 QStringList({QStringLiteral("run"), QStringLiteral("-c"), config}));
        QCOMPARE(adapter.validationArgumentsForConfig(config),
                 QStringList({QStringLiteral("run"), QStringLiteral("-test"),
                              QStringLiteral("-config"), config}));
    }

    void refusesArgumentTemplatesWithoutConfigPlaceholder() {
        const ExternalCoreAdapter adapter(QStringLiteral("/bin/true"),
            {QStringLiteral("run"), QStringLiteral("-c")},
            {QStringLiteral("check")});
        QVERIFY(adapter.argumentsForConfig(QStringLiteral("/tmp/config.json")).isEmpty());
        QVERIFY(adapter.validationArgumentsForConfig(QStringLiteral("/tmp/config.json")).isEmpty());
        QVERIFY(!adapter.isConfigured());
    }

    void recognizesAnExecutableWithCompleteTemplates() {
        const ExternalCoreAdapter adapter(QCoreApplication::applicationFilePath(),
            {QStringLiteral("run"), QStringLiteral("-c"), QStringLiteral("{config}")},
            {QStringLiteral("run"), QStringLiteral("-test"), QStringLiteral("-config"), QStringLiteral("{config}")});
        QVERIFY(!adapter.findExecutable().isEmpty());
        QVERIFY(adapter.isConfigured());
    }

    void validatesUsingXrayCompatibilityContract() {
        const ExternalCoreAdapter adapter(QStringLiteral("/bin/true"),
            {QStringLiteral("run"), QStringLiteral("-c"), QStringLiteral("{config}")},
            {QStringLiteral("run"), QStringLiteral("-test"), QStringLiteral("-config"), QStringLiteral("{config}")});
        QVERIFY(adapter.validateConfig(R"({"outbounds":[{"protocol":"freedom"}]})").valid);
        QVERIFY(!adapter.validateConfig(R"({"outbounds":[]})").valid);
        QVERIFY(!adapter.validateConfig(QByteArray("{invalid")).valid);
    }
};

QTEST_GUILESS_MAIN(ExternalCoreAdapterTests)
#include "test_external_core_adapter.moc"
