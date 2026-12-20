#pragma once

#include <QObject>

class DnsPolicyTests final : public QObject {
    Q_OBJECT

private slots:
    void convertsLegacyDnsServerListsForBothCores();

    void buildsStructuredUdpAndHttpsPolicy();

    void mapsXrayDomainSelectorPrefixesToSingBoxRuleFields();

    void mapsFinalResolverToXrayServerOrder();

    void mapsFinalResolverAndCacheSemanticsPerCore();

    void rejectsUnknownFinalAndDuplicateTags();

    void rejectsInvalidAddressesAndResolverRules();

    void preservesXrayOnlyServerOptionsAndRejectsLossySingBoxConversion();

    void preservesHostsOnlyLegacyXrayDns();

    void preservesLegacyXrayHostsGeositeAndAsIsStrategy();

    void requiresBootstrapResolverForHostnameEndpointsAndDetectsCycles();

    void rejectsPreferenceStrategiesForXrayWithoutChangingSingBoxPolicy();

    void rejectsUnsupportedCoreSpecificSemanticsInsteadOfDroppingThem();
};
