#pragma once

#include <QObject>
#include <QByteArray>
#include <QTemporaryDir>
#include <memory>

class ApplicationControllerImportTests final : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void cleanupTestCase();
    void reportsCurrentProcessResidentMemory();
    void exposesQtRuntimeVersionToQml();
    void createsInstancesWithAutomaticPortsAndReturnsTheirId();
    void createsInstancesWithTheRequestedCoreType();
    void allowsMultipleQuickInstancesToShareActiveProfile();
    void pinsAndReordersServersWithinTheirProfile();
    void editsAndDeletesInstancesWithoutLeavingStaleRegistryEntries();
    void savesChangedProfileAndSelectedServerAtomically();
    void createsNamedProfilesAtomicallyWithUniqueNames();
    void resolvesManualProfileTargetsInCppWithoutDuplicatingDefaults();
    void createsProfileAndSubscriptionThroughOneCppUseCase();
    void loadsAndPersistsFollowSystemPreference();
    void removingProfileDetachesStoppedInstancesAndClearsAutoStart();
    void managesCustomCorePathsWithoutAliasingExecutables();
    void restoresValidatedDatabaseSnapshotAndReopensRepositories();
    void rejectsServerAssignmentsOutsideTheSelectedProfile();
    void validatesInstanceRoutesAndDependencyGraphBeforePersistence();
    void importsWireGuardPeersAtomicallyAndSkipsDuplicates();
    void fetchesConcurrentRequestsThroughTheirOwnSocks5Instances();
    void rejectsOutboundWithNonSelectableDialerDependency();
    void importsXrayConfigWithChainDependencies();
    void importsXrayConfigWithoutDependencies();
    void importsXrayConfigWithMultipleChains();
    void importsBothShadowsocksDialerSettingsShapesAndValidatesWithXray();

private:
    std::unique_ptr<QTemporaryDir> temporary_;
    QByteArray previousPath_;
    bool hadPath_{false};
};
