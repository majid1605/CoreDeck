#pragma once

#include <QObject>

class SingBoxConfigBuilderTests final : public QObject {
    Q_OBJECT
private slots:
    void buildsVlessVmessShadowTlsAndSsh();

    void buildsWarpMasqueOnlyWithSingBoxLxSelected();

    void buildsXhttpOnlyWithSingBoxLxSelected();

    void rejectsInvalidXhttpModeAndIncompatibleSettings();

    void refusesForkFeatureWhenSelectedBinaryIsNotVerified();

    void buildsHysteria2();
    void buildsHysteria2PortHopping();
    void rejectsInvalidHysteria2PortHopping();
    void buildsTuic();
    void buildsAnyTls();
    void buildsNaive();
    void rejectsMissingCredentialsAndMalformedWireGuardKeys();
    void buildsAmneziaWireGuardOnlyWithSingBoxLxSelected();

    void validatesAmneziaWireGuardGenerationBeforeBuilding();

    void buildsWireGuardUserspaceEndpoint();
    void buildsOrderedMultiHopChain();
    void exposesLoopbackTrafficControllerOnReservedApiPort();

    void rejectsPortsWithoutRoomForControllerApi();

    void validatesRequiredOutboundAndOptionalSections();

    void appliesStructuredDnsPolicyAndBootstrapResolver();

    void rejectsXrayOnlyDnsHostsOnSingBox();

    void appliesPerInstanceTlsFragmentation();

    void rejectsInvalidTlsFragmentationFallbackDelay();

    void skipsTlsFragmentationForQuicOutbounds();
};
