#pragma once

#include <QObject>

class XrayConfigBuilderTests final : public QObject {
    Q_OBJECT

private slots:
    void buildsVlessConfigWithIndependentLocalPorts();
    void buildsTrojanAndShadowsocksOutbounds();
    void acceptsServerDialogFieldNamesForVlessAndVmess();
    void includesFingerprintInTlsSettingsForVlessAndVmess();
    void rejectsMalformedServerSettingsAndUnsupportedProtocols();
    void buildsTwoHopChainThroughPreviousOutbound();
    void buildsImportedNativeOutboundsAndRemapsDialerProxy();
    void remapsImportedTopLevelProxySettingsDependency();
    void remapsLegacyNestedProxySettingsDependency();
    void rejectsImportedOutboundWithMissingDialerHop();
    void rejectsRemovedLayer7ProxySettings();
    void appliesPerInstanceDnsAndAdditionalRoutingRules();
    void rejectsMalformedPerInstanceDnsAndRouting();
    void rejectsMissingProtocolCredentials();
    void buildsVmessAndRejectsIncompleteReality();
    void appliesPerInstanceFinalMaskFragmentation();
    void rejectsInvalidFinalMaskFragmentationSettings();
    void requiresCredentialsForNonLoopbackListen();
};
