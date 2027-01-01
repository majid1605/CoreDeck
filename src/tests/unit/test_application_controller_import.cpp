#include "test_application_controller_import.h"
#include "ui/application_controller.h"
#include "infrastructure/storage_paths.h"
#include "infrastructure/database_connection.h"
#include "infrastructure/database_backup_service.h"
#include "infrastructure/instance_repository.h"
#include "infrastructure/profile_repository.h"
#include "core/xray_config_builder.h"
#include "core/chain_server_resolver.h"
#include "runtime/process_stats.h"
#include <QTemporaryDir>
#include <QFile>
#include <QFileDevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QtTest>
#include <QTcpServer>
#include <QTcpSocket>
#include <QSignalSpy>
#include <QMap>
#include <QSharedPointer>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryFile>
#include <QtGlobal>
#include <algorithm>

void ApplicationControllerImportTests::initTestCase() {
        QCoreApplication::setOrganizationName("CoreDeckTest");
        QCoreApplication::setApplicationName("ApplicationControllerImportTest");
    }

void ApplicationControllerImportTests::init() {
        // Every test gets a fresh database and QSettings location. Sharing one
        // data directory made test order affect profile IDs, Instance references,
        // import counts, and removal behavior.
        temporary_.reset(new QTemporaryDir());
        QVERIFY(temporary_->isValid());
        qputenv("COREDECK_PORTABLE_DATA_DIR", temporary_->path().toUtf8());
#ifdef Q_OS_LINUX
        // ApplicationController integration tests exercise real repository writes.
        // Provide a tiny test-only secret-tool executable so headless CI does not
        // depend on a running desktop Secret Service. Production code has no such
        // file fallback; this executable is visible only through this test's PATH.
        hadPath_ = qEnvironmentVariableIsSet("PATH");
        previousPath_ = qgetenv("PATH");
        const QString binDirectory = temporary_->filePath(QStringLiteral("test-bin"));
        QVERIFY(QDir().mkpath(binDirectory));
        const QString secretPath = temporary_->filePath(QStringLiteral("fake-secret-service-item"));
        const QString toolPath = QDir(binDirectory).filePath(QStringLiteral("secret-tool"));
        QFile tool(toolPath);
        QVERIFY(tool.open(QIODevice::WriteOnly | QIODevice::Truncate));
        const QByteArray script = QStringLiteral(
            "#!/bin/sh\n"
            "set -eu\n"
            "secret_path='%1'\n"
            "case \"$1\" in\n"
            "  search) if [ -f \"$secret_path\" ]; then printf \"CoreDeck credential item\\n\"; fi; exit 0 ;;\n"
            "  lookup) if [ -f \"$secret_path\" ]; then cat \"$secret_path\"; else exit 1; fi ;;\n"
            "  store) cat > \"$secret_path\"; chmod 600 \"$secret_path\" ;;\n"
            "  *) exit 2 ;;\n"
            "esac\n").arg(secretPath).toUtf8();
        QCOMPARE(tool.write(script), static_cast<qint64>(script.size()));
        tool.close();
        QVERIFY(tool.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        qputenv("PATH", (binDirectory + QDir::listSeparator() + QString::fromLocal8Bit(previousPath_)).toLocal8Bit());
#endif
        coredeck::StoragePaths::configureSettings();
    }

void ApplicationControllerImportTests::cleanup() {
        qunsetenv("COREDECK_PORTABLE_DATA_DIR");
#ifdef Q_OS_LINUX
        if (hadPath_) qputenv("PATH", previousPath_);
        else qunsetenv("PATH");
#endif
        temporary_.reset();
    }

void ApplicationControllerImportTests::cleanupTestCase() {
        qunsetenv("COREDECK_PORTABLE_DATA_DIR");
    }

void ApplicationControllerImportTests::reportsCurrentProcessResidentMemory() {
        const auto first = coredeck::getProcessStats(QCoreApplication::applicationPid());
        QVERIFY(first.valid);
        QVERIFY(first.memoryBytes > 0);
        QTest::qWait(100);
        const auto second = coredeck::getProcessStats(QCoreApplication::applicationPid());
        QVERIFY(second.valid);
        QVERIFY(second.memoryBytes > 0);
        QVERIFY(second.cpuPercent >= 0.0);
    }

void ApplicationControllerImportTests::exposesQtRuntimeVersionToQml() {
        coredeck::ApplicationController controller;
        QVERIFY(controller.metaObject()->indexOfMethod("qtRuntimeVersion()") >= 0);
        QVERIFY(!controller.qtRuntimeVersion().isEmpty());
    }

void ApplicationControllerImportTests::createsInstancesWithAutomaticPortsAndReturnsTheirId() {
        coredeck::ApplicationController controller;
        QSignalSpy operationSpy(&controller, &coredeck::ApplicationController::operationCompleted);

        const QString createdId = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("Automatically allocated Instance"), QStringLiteral("xray"),
            0, 0, QString(), QString(), 1, false);
        QVERIFY2(!createdId.isEmpty(), "The backend did not return the newly-created Instance ID");
        QVERIFY(!operationSpy.isEmpty());
        QVERIFY(operationSpy.last().at(0).toBool());

        QVariantMap created;
        for (const QVariant& value : controller.instances()) {
            const QVariantMap candidate = value.toMap();
            if (candidate.value(QStringLiteral("id")).toString() == createdId) {
                created = candidate;
                break;
            }
        }
        QVERIFY(!created.isEmpty());
        const int socksPort = created.value(QStringLiteral("socksPort")).toInt();
        const int httpPort = created.value(QStringLiteral("httpPort")).toInt();
        QVERIFY(socksPort >= 1 && socksPort <= 45535);
        QVERIFY(httpPort >= 1 && httpPort <= 65535);
        QVERIFY(socksPort != httpPort);

        const int countBeforeDuplicate = controller.instances().size();
        const QString rejectedId = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("Duplicate port Instance"), QStringLiteral("xray"),
            socksPort, httpPort, QString(), QString(), 1, false);
        QVERIFY(rejectedId.isEmpty());
        QCOMPARE(controller.instances().size(), countBeforeDuplicate);
        QVERIFY(!operationSpy.isEmpty());
        QVERIFY(!operationSpy.last().at(0).toBool());

        const QString invalidNegativeId = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("Negative ports"), QStringLiteral("xray"),
            -1, -1, QString(), QString(), 1, false);
        QVERIFY(invalidNegativeId.isEmpty());
        QCOMPARE(controller.instances().size(), countBeforeDuplicate);
        QVERIFY(!operationSpy.last().at(0).toBool());
}

void ApplicationControllerImportTests::createsInstancesWithTheRequestedCoreType() {
        coredeck::ApplicationController controller;

        const QString singBoxId = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("Requested sing-box"), QStringLiteral("sing-box"),
            0, 0, QString(), QString(), 1, false);
        QVERIFY(!singBoxId.isEmpty());
        QCOMPARE(controller.getInstanceDetailsFromUi(singBoxId).value(QStringLiteral("core")).toString(),
                 QStringLiteral("singbox"));

        const QString concordId = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("Requested Concord"), QStringLiteral("concord"),
            0, 0, QString(), QString(), 1, false);
        QVERIFY(!concordId.isEmpty());
        QCOMPARE(controller.getInstanceDetailsFromUi(concordId).value(QStringLiteral("core")).toString(),
                 QStringLiteral("concord"));
}
 
void ApplicationControllerImportTests::allowsMultipleQuickInstancesToShareActiveProfile() {
        coredeck::ApplicationController controller;
        const QString profileId = controller.createProfileFromUi(QStringLiteral("Shared profile"));
        QVERIFY(!profileId.isEmpty());
        controller.setActiveProfileId(profileId);
        const QString dnsJson = QStringLiteral(R"({"servers":["9.9.9.9"]})");
        const QString routingJson = QStringLiteral(R"({"rules":[{"type":"field","domain":["domain:example.org"],"outboundTag":"direct"}],"domainStrategy":"IPIfNonMatch"})");
        QVERIFY(controller.saveProfileRoutingDns(profileId, {
            {QStringLiteral("dnsJson"), dnsJson},
            {QStringLiteral("routingRulesJson"), routingJson}
        }));
        const QVariantMap savedDefaults = controller.getProfileRoutingDns(profileId);
        QCOMPARE(savedDefaults.value(QStringLiteral("dnsJson")).toString(), dnsJson);
        QCOMPARE(savedDefaults.value(QStringLiteral("routingRulesJson")).toString(), routingJson);
        QVERIFY(!controller.saveProfileRoutingDns(profileId, {
            {QStringLiteral("dnsJson"), QStringLiteral("{invalid")},
            {QStringLiteral("routingRulesJson"), routingJson}
        }));
        QCOMPARE(controller.getProfileRoutingDns(profileId).value(QStringLiteral("dnsJson")).toString(), dnsJson);

        controller.addInstanceFromUi();
        controller.addInstanceFromUi();

        int assignedCount = 0;
        for (const QVariant& value : controller.instances()) {
            const QVariantMap instance = value.toMap();
            if (instance.value(QStringLiteral("profileId")).toString() != profileId)
                continue;
            ++assignedCount;
            QCOMPARE(instance.value(QStringLiteral("dns")).toString(), dnsJson);
            const QJsonDocument actualRules = QJsonDocument::fromJson(
                instance.value(QStringLiteral("routingRules")).toString().toUtf8());
            const QJsonDocument expectedRules = QJsonDocument::fromJson(
                R"([{"type":"field","domain":["domain:example.org"],"outboundTag":"direct"}])");
            QCOMPARE(actualRules.array(), expectedRules.array());
            QVERIFY(instance.value(QStringLiteral("options")).toString().contains(QStringLiteral("IPIfNonMatch")));
        }
        QCOMPARE(assignedCount, 2);
    }

void ApplicationControllerImportTests::pinsAndReordersServersWithinTheirProfile() {
        coredeck::ApplicationController controller;
        const QString profileId = controller.createProfileFromUi(QStringLiteral("Pin test profile"));
        QVERIFY(!profileId.isEmpty());

        controller.addServerFromUi(profileId, QStringLiteral("vless"), QStringLiteral("First"),
            QStringLiteral("first.example.net"), 443, QStringLiteral("{}"));
        controller.addServerFromUi(profileId, QStringLiteral("trojan"), QStringLiteral("Second"),
            QStringLiteral("second.example.net"), 443, QStringLiteral("{}"));
        auto servers = controller.getProfileServers(profileId);
        QCOMPARE(servers.size(), 2);
        const QVariantMap allByProfile = controller.getAllProfileServersFromUi();
        QCOMPARE(allByProfile.value(profileId).toList().size(), 2);
        const QString firstId = servers.at(0).toMap().value(QStringLiteral("id")).toString();
        const QString secondId = servers.at(1).toMap().value(QStringLiteral("id")).toString();
        QVERIFY(!firstId.isEmpty());
        QVERIFY(!secondId.isEmpty());

        const QString otherProfileId = controller.createProfileFromUi(QStringLiteral("Other pin profile"));
        QVERIFY(!otherProfileId.isEmpty());
        controller.setServerPinnedFromUi(otherProfileId, firstId, true);
        servers = controller.getProfileServers(profileId);
        QVERIFY(!servers.at(0).toMap().value(QStringLiteral("pinned")).toBool());

        controller.setServerPinnedFromUi(profileId, firstId, true);
        controller.setServerPinnedFromUi(profileId, secondId, true);
        controller.reorderPinnedServersFromUi(profileId, {secondId, firstId});

        servers = controller.getProfileServers(profileId);
        QCOMPARE(servers.size(), 2);
        QCOMPARE(servers.at(0).toMap().value(QStringLiteral("id")).toString(), secondId);
        QCOMPARE(servers.at(1).toMap().value(QStringLiteral("id")).toString(), firstId);
        QVERIFY(servers.at(0).toMap().value(QStringLiteral("pinned")).toBool());
        QVERIFY(servers.at(1).toMap().value(QStringLiteral("pinned")).toBool());
    }

void ApplicationControllerImportTests::editsAndDeletesInstancesWithoutLeavingStaleRegistryEntries() {
        coredeck::ApplicationController controller;
        const QString firstId = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("CRUD first"), QStringLiteral("xray"), 0, 0,
            QString(), QString(), 1, false);
        const QString secondId = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("CRUD second"), QStringLiteral("xray"), 0, 0,
            QString(), QString(), 1, false);
        QVERIFY(!firstId.isEmpty());
        QVERIFY(!secondId.isEmpty());

        const QVariantMap firstBefore = controller.getInstanceDetailsFromUi(firstId);
        const QVariantMap secondBefore = controller.getInstanceDetailsFromUi(secondId);
        QVERIFY(!firstBefore.isEmpty());
        QVERIFY(!secondBefore.isEmpty());

        QSignalSpy operationSpy(&controller, &coredeck::ApplicationController::operationCompleted);
        controller.saveInstanceSettingsAndServerFromUi(firstId,
            secondBefore.value(QStringLiteral("name")).toString(), QString(),
            QStringLiteral("xray"), firstBefore.value(QStringLiteral("socksPort")).toInt(),
            firstBefore.value(QStringLiteral("httpPort")).toInt(), 1, false,
            firstBefore.value(QStringLiteral("serverId")).toString(), false);
        QVERIFY(!operationSpy.isEmpty());
        QVERIFY(!operationSpy.last().at(0).toBool());
        QCOMPARE(controller.getInstanceDetailsFromUi(firstId).value(QStringLiteral("name")).toString(),
                 QStringLiteral("CRUD first"));
        bool foundFirstInRegistry = false;
        for (const QVariant& value : controller.instances()) {
            const QVariantMap current = value.toMap();
            if (current.value(QStringLiteral("id")).toString() != firstId) continue;
            foundFirstInRegistry = true;
            QCOMPARE(current.value(QStringLiteral("name")).toString(), QStringLiteral("CRUD first"));
        }
        QVERIFY(foundFirstInRegistry);

        controller.saveInstanceSettingsAndServerFromUi(firstId, QStringLiteral("Invalid negative port"),
            firstBefore.value(QStringLiteral("profileId")).toString(), QStringLiteral("xray"),
            -1, firstBefore.value(QStringLiteral("httpPort")).toInt(), 1, false,
            firstBefore.value(QStringLiteral("serverId")).toString(), false);
        QVERIFY(!operationSpy.last().at(0).toBool());
        QCOMPARE(controller.getInstanceDetailsFromUi(firstId).value(QStringLiteral("name")).toString(),
                 QStringLiteral("CRUD first"));

        controller.saveInstanceSettingsAndServerFromUi(firstId, QStringLiteral("CRUD renamed"),
            QString(), QStringLiteral("singbox"),
            firstBefore.value(QStringLiteral("socksPort")).toInt(),
            firstBefore.value(QStringLiteral("httpPort")).toInt(), 2, false,
            firstBefore.value(QStringLiteral("serverId")).toString(), false);
        QVERIFY2(operationSpy.last().at(0).toBool(), qPrintable(operationSpy.last().at(1).toString()));
        const QVariantMap edited = controller.getInstanceDetailsFromUi(firstId);
        QCOMPARE(edited.value(QStringLiteral("name")).toString(), QStringLiteral("CRUD renamed"));
        QCOMPARE(edited.value(QStringLiteral("coreType")).toInt(),
                 static_cast<int>(coredeck::CoreType::SingBox));
        QCOMPARE(edited.value(QStringLiteral("logLevel")).toInt(), 2);

        controller.removeInstanceFromUi(firstId);
        QVERIFY(operationSpy.last().at(0).toBool());
        QVERIFY(controller.getInstanceDetailsFromUi(firstId).isEmpty());
        for (const QVariant& value : controller.instances()) {
            QVERIFY(value.toMap().value(QStringLiteral("id")).toString() != firstId);
        }

        controller.removeInstanceFromUi(secondId);
        QVERIFY(operationSpy.last().at(0).toBool());
        QVERIFY(controller.getInstanceDetailsFromUi(secondId).isEmpty());
    }

void ApplicationControllerImportTests::managesCustomCorePathsWithoutAliasingExecutables() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString executablePath = directory.filePath(QStringLiteral("custom-core"));
        QFile executable(executablePath);
        QVERIFY(executable.open(QIODevice::WriteOnly));
        QCOMPARE(executable.write("#!/bin/sh\nexit 0\n"), qint64(17));
        executable.close();
#ifndef Q_OS_WIN
        QVERIFY(executable.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
#endif

        const bool hadEnvironmentOverride = qEnvironmentVariableIsSet("COREDECK_XRAY_PATH");
        const QByteArray previousEnvironmentOverride = qgetenv("COREDECK_XRAY_PATH");
        qputenv("COREDECK_XRAY_PATH", executablePath.toUtf8());
        coredeck::ApplicationController controller;
        QCOMPARE(controller.getCoreStatus().value(QStringLiteral("xrayPath")).toString(),
                 QFileInfo(executablePath).canonicalFilePath());
        qunsetenv("COREDECK_XRAY_PATH");

        const QString singBoxExecutablePath = directory.filePath(QStringLiteral("custom-sing-box"));
        QFile singBoxExecutable(singBoxExecutablePath);
        QVERIFY(singBoxExecutable.open(QIODevice::WriteOnly));
        QVERIFY(singBoxExecutable.write("#!/bin/sh\\nexit 0\\n") > 0);
        singBoxExecutable.close();
#ifndef Q_OS_WIN
        QVERIFY(singBoxExecutable.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
#endif
        const bool hadSingBoxOverride = qEnvironmentVariableIsSet("COREDECK_SINGBOX_PATH");
        const QByteArray previousSingBoxOverride = qgetenv("COREDECK_SINGBOX_PATH");
        qputenv("COREDECK_SINGBOX_PATH", singBoxExecutablePath.toUtf8());
        QCOMPARE(controller.getCoreStatus().value(QStringLiteral("singBoxPath")).toString(),
                 QFileInfo(singBoxExecutablePath).canonicalFilePath());
        if (hadSingBoxOverride)
            qputenv("COREDECK_SINGBOX_PATH", previousSingBoxOverride);
        else
            qunsetenv("COREDECK_SINGBOX_PATH");

        QSignalSpy operationSpy(&controller, &coredeck::ApplicationController::operationCompleted);
        const QUrl selected = QUrl::fromLocalFile(executablePath);
        controller.setCustomCorePathFromUi(0, selected);
        QVERIFY(operationSpy.last().at(0).toBool());
        QCOMPARE(controller.getCoreStatus().value(QStringLiteral("xrayPath")).toString(),
                 QFileInfo(executablePath).canonicalFilePath());
        QCOMPARE(controller.getCoreStatus().value(QStringLiteral("xrayVersion")).toString(),
                 QStringLiteral("Custom"));

        controller.setCustomCorePathFromUi(1, selected);
        QVERIFY(!operationSpy.last().at(0).toBool());
        QVERIFY(operationSpy.last().at(1).toString().contains(QStringLiteral("same executable")));

        controller.clearCustomCorePathFromUi(0);
        QVERIFY(operationSpy.last().at(0).toBool());
        QVERIFY(controller.getCoreStatus().value(QStringLiteral("xrayPath")).toString()
                != QFileInfo(executablePath).canonicalFilePath());
        QVERIFY(controller.getCoreStatus().value(QStringLiteral("xrayVersion")).toString()
                != QStringLiteral("Custom"));
        if (hadEnvironmentOverride)
            qputenv("COREDECK_XRAY_PATH", previousEnvironmentOverride);
        else
            qunsetenv("COREDECK_XRAY_PATH");
    }

void ApplicationControllerImportTests::savesChangedProfileAndSelectedServerAtomically() {
        coredeck::ApplicationController controller;
        controller.addProfile();
        const auto profiles = controller.profiles();
        QVERIFY(!profiles.isEmpty());
        const QString profileId = profiles.last().toMap().value(QStringLiteral("id")).toString();
        QVERIFY(!profileId.isEmpty());

        controller.addServerFromUi(profileId, QStringLiteral("vless"), QStringLiteral("Assigned server"),
            QStringLiteral("assigned.example.net"), 443,
            QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls","sni":"assigned.example.net"})"));
        const auto servers = controller.getProfileServers(profileId);
        QCOMPARE(servers.size(), 1);
        const QString serverId = servers.first().toMap().value(QStringLiteral("id")).toString();
        QVERIFY(!serverId.isEmpty());

        const QString createdWithServer = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("Created with selected Server"), QStringLiteral("xray"), 0, 0,
            profileId, serverId, 1, true);
        QVERIFY(!createdWithServer.isEmpty());
        const QVariantMap createdDetails = controller.getInstanceDetailsFromUi(createdWithServer);
        QCOMPARE(createdDetails.value(QStringLiteral("profileId")).toString(), profileId);
        QCOMPARE(createdDetails.value(QStringLiteral("serverId")).toString(), serverId);
        QVERIFY(createdDetails.value(QStringLiteral("autoStart")).toBool());
        controller.removeInstanceFromUi(createdWithServer);

        const QString instanceId = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("Profile edit"), QStringLiteral("xray"), 0, 0,
            QString(), QString(), 1, false);
        QVERIFY(!instanceId.isEmpty());
        const QVariantMap before = controller.getInstanceDetailsFromUi(instanceId);

        QSignalSpy operationSpy(&controller, &coredeck::ApplicationController::operationCompleted);
        const bool saved = controller.saveInstanceSettingsAndServerFromUi(instanceId,
            QStringLiteral("Profile edit"), profileId, QStringLiteral("xray"),
            before.value(QStringLiteral("socksPort")).toInt(),
            before.value(QStringLiteral("httpPort")).toInt(), 1, true, serverId, false);
        QVERIFY(saved);
        QVERIFY(!operationSpy.isEmpty());
        QVERIFY(operationSpy.last().at(0).toBool());

        const QVariantMap after = controller.getInstanceDetailsFromUi(instanceId);
        QCOMPARE(after.value(QStringLiteral("profileId")).toString(), profileId);
        QCOMPARE(after.value(QStringLiteral("serverId")).toString(), serverId);
        QVERIFY(after.value(QStringLiteral("autoStart")).toBool());

        const QVariantMap blocked = controller.serverDeletionImpactFromUi(profileId, serverId);
        QVERIFY(!blocked.value(QStringLiteral("allowed")).toBool());
        QVERIFY(blocked.value(QStringLiteral("message")).toString().contains(QStringLiteral("Profile edit")));
        controller.removeServerFromUi(profileId, serverId);
        QVERIFY(!operationSpy.last().at(0).toBool());

        controller.removeInstanceFromUi(instanceId);
        const QVariantMap allowed = controller.serverDeletionImpactFromUi(profileId, serverId);
        QVERIFY(allowed.value(QStringLiteral("allowed")).toBool());
        controller.removeServerFromUi(profileId, serverId);
        QVERIFY(operationSpy.last().at(0).toBool());
    }

void ApplicationControllerImportTests::createsNamedProfilesAtomicallyWithUniqueNames() {
        coredeck::ApplicationController controller;
        const QString firstId = controller.createProfileFromUi(QStringLiteral("Work"));
        const QString secondId = controller.createProfileFromUi(QStringLiteral("work"));
        QVERIFY(!firstId.isEmpty());
        QVERIFY(!secondId.isEmpty());
        QVERIFY(firstId != secondId);

        const QVariantList profiles = controller.profiles();
        QString firstName, secondName;
        for (const QVariant& value : profiles) {
            const QVariantMap profile = value.toMap();
            if (profile.value(QStringLiteral("id")).toString() == firstId)
                firstName = profile.value(QStringLiteral("name")).toString();
            if (profile.value(QStringLiteral("id")).toString() == secondId)
                secondName = profile.value(QStringLiteral("name")).toString();
        }
        QCOMPARE(firstName, QStringLiteral("Work"));
        QCOMPARE(secondName, QStringLiteral("work 2"));
    }

void ApplicationControllerImportTests::restoresValidatedDatabaseSnapshotAndReopensRepositories() {
        coredeck::ApplicationController controller;
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString sourcePath = directory.filePath(QStringLiteral("restore-source.sqlite"));
        const QString snapshotPath = directory.filePath(QStringLiteral("restore-snapshot.sqlite"));
        const QUuid profileId = QUuid::createUuid();
        const QUuid instanceId = QUuid::createUuid();

        {
            coredeck::DatabaseConnection source(sourcePath);
            QVERIFY2(source.isOpen(), qPrintable(source.lastError()));
            coredeck::InstanceRepository instances(source.database());
            coredeck::ProfileRepository profiles(source.database());
            QVERIFY2(instances.isOpen(), qPrintable(instances.lastError()));
            QVERIFY2(profiles.isOpen(), qPrintable(profiles.lastError()));

            coredeck::Profile profile;
            profile.id = profileId;
            profile.name = QStringLiteral("Restored Profile");
            QVERIFY2(profiles.saveProfile(profile), qPrintable(profiles.lastError()));

            coredeck::Instance instance;
            instance.id = instanceId;
            instance.name = QStringLiteral("Restored Instance");
            instance.socksPort = 21080;
            instance.httpPort = 21081;
            instance.profileId = profileId;
            QVERIFY2(instances.save(instance), qPrintable(instances.lastError()));

            QString backupError;
            QVERIFY2(coredeck::DatabaseBackupService::createSnapshot(source.database(), snapshotPath, &backupError),
                     qPrintable(backupError));
        }

        QSignalSpy operationSpy(&controller, &coredeck::ApplicationController::operationCompleted);
        QVERIFY2(controller.restoreDataFromFile(snapshotPath), "The validated database snapshot was not restored.");
        QVERIFY(!operationSpy.isEmpty());
        QVERIFY(operationSpy.last().at(0).toBool());

        const QVariantList restoredProfiles = controller.profiles();
        const bool profileRestored = std::any_of(restoredProfiles.cbegin(), restoredProfiles.cend(),
            [&](const QVariant& value) {
                return value.toMap().value(QStringLiteral("id")).toString()
                    == profileId.toString(QUuid::WithoutBraces);
            });
        QVERIFY(profileRestored);
        const QVariantList restoredInstances = controller.instances();
        const bool instanceRestored = std::any_of(restoredInstances.cbegin(), restoredInstances.cend(),
            [&](const QVariant& value) {
                return value.toMap().value(QStringLiteral("id")).toString()
                    == instanceId.toString(QUuid::WithoutBraces);
            });
        QVERIFY(instanceRestored);
    }

void ApplicationControllerImportTests::resolvesManualProfileTargetsInCppWithoutDuplicatingDefaults() {
        QTemporaryDir isolatedData;
        QVERIFY(isolatedData.isValid());
        const bool hadDataOverride = qEnvironmentVariableIsSet("COREDECK_PORTABLE_DATA_DIR");
        const QByteArray previousDataOverride = qgetenv("COREDECK_PORTABLE_DATA_DIR");
        qputenv("COREDECK_PORTABLE_DATA_DIR", isolatedData.path().toUtf8());
        {
            coredeck::ApplicationController controller;
            const QString firstTarget = controller.manualProfileTargetFromUi(QString());
            QVERIFY(!firstTarget.isEmpty());
            QCOMPARE(controller.profiles().size(), 1);
            QCOMPARE(controller.getProfileName(firstTarget), QStringLiteral("My Servers"));
            QCOMPARE(controller.manualProfileTargetFromUi(QString()), firstTarget);
            QCOMPARE(controller.profiles().size(), 1);

            const QString explicitProfile = controller.createProfileFromUi(QStringLiteral("Explicit workspace"));
            QVERIFY(!explicitProfile.isEmpty());
            QCOMPARE(controller.manualProfileTargetFromUi(explicitProfile), explicitProfile);
            QVERIFY(controller.manualProfileTargetFromUi(QStringLiteral("not-a-profile-id")).isEmpty());
            QCOMPARE(controller.profiles().size(), 2);
        }
        if (hadDataOverride)
            qputenv("COREDECK_PORTABLE_DATA_DIR", previousDataOverride);
        else
            qunsetenv("COREDECK_PORTABLE_DATA_DIR");
    }

void ApplicationControllerImportTests::createsProfileAndSubscriptionThroughOneCppUseCase() {
        QTemporaryDir isolatedData;
        QVERIFY(isolatedData.isValid());
        const bool hadDataOverride = qEnvironmentVariableIsSet("COREDECK_PORTABLE_DATA_DIR");
        const QByteArray previousDataOverride = qgetenv("COREDECK_PORTABLE_DATA_DIR");
        qputenv("COREDECK_PORTABLE_DATA_DIR", isolatedData.path().toUtf8());
        {
            coredeck::ApplicationController controller;
            const QString profileId = controller.createProfileWithSubscriptionFromUi(
                QStringLiteral("Workspace with feed"),
                QStringLiteral("https://feed.example.net/nodes"), 720);
            QVERIFY(!profileId.isEmpty());
            const QVariantList subscriptions = controller.getProfileSubscriptionsFromUi(profileId);
            QCOMPARE(subscriptions.size(), 1);
            QCOMPARE(subscriptions.first().toMap().value(QStringLiteral("name")).toString(),
                     QStringLiteral("Workspace with feed"));
            QCOMPARE(subscriptions.first().toMap().value(QStringLiteral("refreshInterval")).toInt(), 720);

            QVERIFY(controller.createProfileWithSubscriptionFromUi(
                QStringLiteral("Invalid feed"), QStringLiteral("file:///etc/passwd"), 720).isEmpty());
            QCOMPARE(controller.profiles().size(), 1);
        }
        if (hadDataOverride)
            qputenv("COREDECK_PORTABLE_DATA_DIR", previousDataOverride);
        else
            qunsetenv("COREDECK_PORTABLE_DATA_DIR");
    }

void ApplicationControllerImportTests::loadsAndPersistsFollowSystemPreference() {
        QTemporaryDir isolatedData;
        QVERIFY(isolatedData.isValid());
        const bool hadDataOverride = qEnvironmentVariableIsSet("COREDECK_PORTABLE_DATA_DIR");
        const QByteArray previousDataOverride = qgetenv("COREDECK_PORTABLE_DATA_DIR");
        qputenv("COREDECK_PORTABLE_DATA_DIR", isolatedData.path().toUtf8());
        {
            coredeck::ApplicationController controller;
            QVERIFY(!controller.followSystem());
            controller.setAppearancePreferenceFromUi(QStringLiteral("followSystem"), true);
            QVERIFY(controller.followSystem());
        }
        {
            coredeck::ApplicationController restored;
            QVERIFY(restored.followSystem());
            restored.setAppearancePreferenceFromUi(QStringLiteral("followSystem"), false);
            QVERIFY(!restored.followSystem());
        }
        if (hadDataOverride)
            qputenv("COREDECK_PORTABLE_DATA_DIR", previousDataOverride);
        else
            qunsetenv("COREDECK_PORTABLE_DATA_DIR");
    }

void ApplicationControllerImportTests::removingProfileDetachesStoppedInstancesAndClearsAutoStart() {
        coredeck::ApplicationController controller;
        const QString profileId = controller.createProfileFromUi(QStringLiteral("Temporary Profile"));
        QVERIFY(!profileId.isEmpty());
        controller.addServerFromUi(profileId, QStringLiteral("vless"), QStringLiteral("Detachment server"),
            QStringLiteral("detach.example.net"), 443,
            QStringLiteral(R"({"uuid":"22222222-2222-4222-8222-222222222222","securityType":"tls","sni":"detach.example.net"})"));
        const QVariantList profileServers = controller.getProfileServers(profileId);
        QCOMPARE(profileServers.size(), 1);
        const QString serverId = profileServers.first().toMap().value(QStringLiteral("id")).toString();
        const QString instanceId = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("Detached Instance"), QStringLiteral("xray"), 0, 0,
            profileId, serverId, 1, true);
        QVERIFY(!instanceId.isEmpty());

        QSignalSpy operationSpy(&controller, &coredeck::ApplicationController::operationCompleted);
        controller.removeProfile(profileId);
        QVERIFY(!operationSpy.isEmpty());
        QVERIFY(operationSpy.last().at(0).toBool());

        const QVariantMap details = controller.getInstanceDetailsFromUi(instanceId);
        QVERIFY(details.value(QStringLiteral("profileId")).toString().isEmpty());
        QVERIFY(details.value(QStringLiteral("serverId")).toString().isEmpty());
        QVERIFY(!details.value(QStringLiteral("autoStart")).toBool());
    }

void ApplicationControllerImportTests::rejectsServerAssignmentsOutsideTheSelectedProfile() {
        coredeck::ApplicationController controller;
        QTest::qWait(100);

        const auto createProfile = [&controller]() {
            controller.addProfile();
            QCoreApplication::processEvents();
            const auto values = controller.profiles();
            return values.isEmpty() ? QString() : values.last().toMap()
                .value(QStringLiteral("id")).toString();
        };
        const QString sourceProfileId = createProfile();
        const QString targetProfileId = createProfile();
        QVERIFY(!sourceProfileId.isEmpty());
        QVERIFY(!targetProfileId.isEmpty());
        QVERIFY(sourceProfileId != targetProfileId);

        const QString config = QStringLiteral(R"({
            "outbounds": [{
                "tag": "proxy",
                "protocol": "vless",
                "settings": {"vnext": [{
                    "address": "server.example.net",
                    "port": 443,
                    "users": [{"id": "11111111-1111-4111-8111-111111111111", "encryption": "none"}]
                }]}
            }]
        })");
        QSignalSpy importSpy(&controller, &coredeck::ApplicationController::operationCompleted);
        controller.importXrayConfig(sourceProfileId, config);
        QVERIFY(!importSpy.isEmpty());
        QVERIFY2(importSpy.last().at(0).toBool(), qPrintable(importSpy.last().at(1).toString()));

        const auto sourceServers = controller.getProfileServers(sourceProfileId);
        QVERIFY(!sourceServers.isEmpty());
        const QString serverId = sourceServers.first().toMap()
            .value(QStringLiteral("id")).toString();
        QVERIFY(!serverId.isEmpty());

        const int before = controller.instances().size();
        QSignalSpy operationSpy(&controller, &coredeck::ApplicationController::operationCompleted);
        const QString rejected = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("Cross-profile assignment"), QStringLiteral("xray"),
            0, 0, targetProfileId, serverId, 1, false);
        QVERIFY(rejected.isEmpty());
        QCOMPARE(controller.instances().size(), before);
        QVERIFY(!operationSpy.isEmpty());
        QVERIFY(!operationSpy.last().at(0).toBool());
        QVERIFY(operationSpy.last().at(1).toString().contains(
            QStringLiteral("does not belong to the assigned Profile")));

        const QString malformed = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("Malformed server assignment"), QStringLiteral("xray"),
            0, 0, sourceProfileId, QStringLiteral("not-a-uuid"), 1, false);
        QVERIFY(malformed.isEmpty());
        QCOMPARE(controller.instances().size(), before);

        const QString valid = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("Valid server assignment"), QStringLiteral("xray"),
            0, 0, sourceProfileId, serverId, 1, false);
        QVERIFY(!valid.isEmpty());
        const auto details = controller.getInstanceDetailsFromUi(valid);
        QCOMPARE(details.value(QStringLiteral("serverId")).toString(), serverId);
        QCOMPARE(details.value(QStringLiteral("profileId")).toString(), sourceProfileId);

        // A syntactically valid but nonexistent Profile must never be persisted.
        const QString missingProfileId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        QSignalSpy settingsSpy(&controller, &coredeck::ApplicationController::operationCompleted);
        controller.saveInstanceSettingsAndServerFromUi(valid, QStringLiteral("Valid server assignment"),
            missingProfileId, QStringLiteral("xray"), details.value(QStringLiteral("socksPort")).toInt(),
            details.value(QStringLiteral("httpPort")).toInt(), 1, false,
            details.value(QStringLiteral("serverId")).toString(), false);
        QVERIFY(!settingsSpy.isEmpty());
        QVERIFY(!settingsSpy.last().at(0).toBool());
        QCOMPARE(controller.getInstanceDetailsFromUi(valid).value(QStringLiteral("profileId")).toString(),
            sourceProfileId);

        // A malformed Server ID is rejected without changing the existing assignment.
        QVERIFY(!controller.selectServerForInstanceFromUi(valid, QStringLiteral("not-a-uuid")));
        QCOMPARE(controller.getInstanceDetailsFromUi(valid).value(QStringLiteral("serverId")).toString(),
            serverId);
    }

void ApplicationControllerImportTests::validatesInstanceRoutesAndDependencyGraphBeforePersistence() {
        coredeck::ApplicationController controller;
        const QString profileId = controller.createProfileFromUi(QStringLiteral("Dependency validation"));
        QVERIFY(!profileId.isEmpty());

        const QString vlessSettings = QStringLiteral(R"({"uuid":"11111111-1111-4111-8111-111111111111","securityType":"tls","sni":"edge.example.net"})");
        controller.addServerFromUi(profileId, QStringLiteral("vless"), QStringLiteral("Upstream VLESS"),
            QStringLiteral("edge.example.net"), 443, vlessSettings);
        const QVariantList initialServers = controller.getProfileServers(profileId);
        QCOMPARE(initialServers.size(), 1);
        const QString upstreamServerId = initialServers.first().toMap().value(QStringLiteral("id")).toString();

        const QString upstreamId = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("Dependency upstream"), QStringLiteral("xray"), 0, 0,
            profileId, upstreamServerId, 1, false);
        QVERIFY2(!upstreamId.isEmpty(), "A valid Xray server assignment should be persisted.");

        const QVariantMap upstreamDetails = controller.getInstanceDetailsFromUi(upstreamId);
        const int upstreamSocksPort = upstreamDetails.value(QStringLiteral("socksPort")).toInt();
        const QString dependentSettings = QStringLiteral(R"({"coreDeckInstanceId":"%1"})").arg(upstreamId);
        controller.addServerFromUi(profileId, QStringLiteral("socks"), QStringLiteral("Dependent SOCKS"),
            QStringLiteral("127.0.0.1"), upstreamSocksPort, dependentSettings);
        const QVariantList servers = controller.getProfileServers(profileId);
        QCOMPARE(servers.size(), 2);
        const QString dependentServerId = servers.last().toMap().value(QStringLiteral("id")).toString();

        const QString dependentId = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("Dependency consumer"), QStringLiteral("xray"), 0, 0,
            profileId, dependentServerId, 1, false);
        QVERIFY2(!dependentId.isEmpty(), "A dependency on a configured CoreDeck Instance should be accepted.");

        const QVariantMap dependentDetails = controller.getInstanceDetailsFromUi(dependentId);
        QSignalSpy operationSpy(&controller, &coredeck::ApplicationController::operationCompleted);
        const bool detached = controller.saveInstanceSettingsAndServerFromUi(
            upstreamId, QStringLiteral("Dependency upstream"), profileId, QStringLiteral("xray"),
            upstreamDetails.value(QStringLiteral("socksPort")).toInt(),
            upstreamDetails.value(QStringLiteral("httpPort")).toInt(), 1, false, QString(), false);
        QVERIFY(!detached);
        QVERIFY(!operationSpy.isEmpty());
        QVERIFY(!operationSpy.last().at(0).toBool());
        QVERIFY(operationSpy.last().at(1).toString().contains(QStringLiteral("Upstream Instance")));
        QCOMPARE(controller.getInstanceDetailsFromUi(upstreamId).value(QStringLiteral("serverId")).toString(),
            upstreamServerId);
        QCOMPARE(controller.getInstanceDetailsFromUi(dependentId).value(QStringLiteral("serverId")).toString(),
            dependentServerId);

        const QString missingDependencySettings = QStringLiteral(R"({"coreDeckInstanceId":"%1"})")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
        controller.addServerFromUi(profileId, QStringLiteral("socks"), QStringLiteral("Missing upstream"),
            QStringLiteral("127.0.0.1"), 1080, missingDependencySettings);
        const QString missingServerId = controller.getProfileServers(profileId).last().toMap()
            .value(QStringLiteral("id")).toString();
        const int countBefore = controller.instances().size();
        const QString rejected = controller.createInstanceWithSettingsFromUi(
            QStringLiteral("Missing dependency consumer"), QStringLiteral("xray"), 0, 0,
            profileId, missingServerId, 1, false);
        QVERIFY(rejected.isEmpty());
        QCOMPARE(controller.instances().size(), countBefore);
        QVERIFY(!operationSpy.last().at(0).toBool());
        QVERIFY(operationSpy.last().at(1).toString().contains(QStringLiteral("missing CoreDeck Instance")));
        Q_UNUSED(dependentDetails);
    }

void ApplicationControllerImportTests::importsWireGuardPeersAtomicallyAndSkipsDuplicates() {
        coredeck::ApplicationController controller;
        const QString profileId = controller.createProfileFromUi(QStringLiteral("WireGuard import"));
        QVERIFY(!profileId.isEmpty());
        const QString key = QStringLiteral("AQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQE=");
        const QString config = QStringLiteral(
            "[Interface]\nPrivateKey = %1\nAddress = 10.0.0.2/32\nMTU = 1420\n"
            "[Peer]\nPublicKey = %1\nEndpoint = wg.example.net:51820\nAllowedIPs = 0.0.0.0/0\n"
            "PersistentKeepalive = off\n").arg(key);

        QSignalSpy operationSpy(&controller, &coredeck::ApplicationController::operationCompleted);
        QCOMPARE(controller.importWireGuardConfigFromUi(profileId, config, QString(), QStringLiteral("wg.conf")), 1);
        QCOMPARE(controller.getProfileServers(profileId).size(), 1);
        const QVariantMap imported = controller.getProfileServers(profileId).first().toMap();
        QCOMPARE(imported.value(QStringLiteral("protocol")).toString(), QStringLiteral("wireguard"));
        QCOMPARE(imported.value(QStringLiteral("address")).toString(), QStringLiteral("wg.example.net"));
        QCOMPARE(imported.value(QStringLiteral("port")).toInt(), 51820);

        QCOMPARE(controller.importWireGuardConfigFromUi(profileId, config, QString(), QStringLiteral("wg.conf")), 0);
        QCOMPARE(controller.getProfileServers(profileId).size(), 1);
        QVERIFY(!operationSpy.isEmpty());
        QVERIFY(operationSpy.last().at(0).toBool());

        const int rejected = controller.importWireGuardConfigFromUi(
            profileId, config, QStringLiteral("1.x"), QStringLiteral("invalid.conf"));
        QCOMPARE(rejected, -1);
        QCOMPARE(controller.getProfileServers(profileId).size(), 1);
        QVERIFY(!operationSpy.last().at(0).toBool());
    }

void ApplicationControllerImportTests::fetchesConcurrentRequestsThroughTheirOwnSocks5Instances() {
        coredeck::ApplicationController controller;
        QTest::qWait(100);

        const auto freePair = [](int startPort) {
            for (int port = startPort; port < 44000; port += 2) {
                QTcpServer socksProbe, httpProbe, apiProbe;
                if (socksProbe.listen(QHostAddress::LocalHost, static_cast<quint16>(port)) &&
                    httpProbe.listen(QHostAddress::LocalHost, static_cast<quint16>(port + 1)) &&
                    apiProbe.listen(QHostAddress::LocalHost, static_cast<quint16>(port + 20000))) {
                    socksProbe.close(); httpProbe.close(); apiProbe.close();
                    return port;
                }
            }
            return 0;
        };

        const int firstPort = freePair(36000);
        QVERIFY(firstPort > 0);
        const int secondPort = freePair(firstPort + 4);
        QVERIFY(secondPort > 0);

        controller.createInstanceWithSettingsFromUi(QStringLiteral("SOCKS fetch one"),
            QStringLiteral("xray"), firstPort, firstPort + 1, QString(), QString(), 1, false);
        controller.createInstanceWithSettingsFromUi(QStringLiteral("SOCKS fetch two"),
            QStringLiteral("xray"), secondPort, secondPort + 1, QString(), QString(), 1, false);
        const auto instances = controller.instances();
        QVERIFY(instances.size() >= 2);

        QString firstId, secondId;
        for (const auto& value : instances) {
            const auto item = value.toMap();
            if (item.value(QStringLiteral("name")).toString() == QStringLiteral("SOCKS fetch one"))
                firstId = item.value(QStringLiteral("id")).toString();
            if (item.value(QStringLiteral("name")).toString() == QStringLiteral("SOCKS fetch two"))
                secondId = item.value(QStringLiteral("id")).toString();
        }
        QVERIFY(!firstId.isEmpty());
        QVERIFY(!secondId.isEmpty());

        const auto attachSocksMock = [](QTcpServer& server, const QByteArray& responseBody,
                                        bool& handshakeSeen, bool& requestSeen) {
            QObject::connect(&server, &QTcpServer::newConnection, &server,
                [&server, responseBody, &handshakeSeen, &requestSeen] {
                    while (server.hasPendingConnections()) {
                        QTcpSocket* socket = server.nextPendingConnection();
                        auto buffer = QSharedPointer<QByteArray>::create();
                        auto stage = QSharedPointer<int>::create(0);
                        QObject::connect(socket, &QTcpSocket::readyRead, &server,
                            [socket, buffer, stage, responseBody, &handshakeSeen, &requestSeen] {
                                *buffer += socket->readAll();
                                if (*stage == 0 && buffer->size() >= 2) {
                                    const int methodCount = static_cast<unsigned char>(buffer->at(1));
                                    if (buffer->size() < 2 + methodCount) return;
                                    buffer->remove(0, 2 + methodCount);
                                    socket->write(QByteArray::fromHex("0500"));
                                    handshakeSeen = true;
                                    *stage = 1;
                                }
                                if (*stage == 1 && buffer->size() >= 4) {
                                    const int addressType = static_cast<unsigned char>(buffer->at(3));
                                    int addressLength = 0;
                                    int requestLength = 0;
                                    if (addressType == 1) { addressLength = 4; requestLength = 4 + 4 + 2; }
                                    else if (addressType == 4) { addressLength = 16; requestLength = 4 + 16 + 2; }
                                    else if (addressType == 3) {
                                        if (buffer->size() < 5) return;
                                        addressLength = static_cast<unsigned char>(buffer->at(4));
                                        requestLength = 4 + 1 + addressLength + 2;
                                    } else return;
                                    Q_UNUSED(addressLength);
                                    if (buffer->size() < requestLength) return;
                                    buffer->remove(0, requestLength);
                                    socket->write(QByteArray::fromHex("050000017f0000010000"));
                                    *stage = 2;
                                }
                                if (*stage == 2 && buffer->contains("\r\n\r\n")) {
                                    requestSeen = true;
                                    const QByteArray response = QByteArray("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: ") +
                                        QByteArray::number(responseBody.size()) +
                                        QByteArray("\r\nConnection: close\r\n\r\n") + responseBody;
                                    socket->write(response);
                                    socket->disconnectFromHost();
                                    *stage = 3;
                                }
                            });
                    }
                });
        };

        QTcpServer firstProxy, secondProxy;
        QVERIFY(firstProxy.listen(QHostAddress::LocalHost, static_cast<quint16>(firstPort)));
        QVERIFY(secondProxy.listen(QHostAddress::LocalHost, static_cast<quint16>(secondPort)));
        bool firstHandshake = false, firstRequest = false;
        bool secondHandshake = false, secondRequest = false;
        attachSocksMock(firstProxy, QByteArray(R"({"ip":"198.51.100.10"})"), firstHandshake, firstRequest);
        attachSocksMock(secondProxy, QByteArray(R"({"ip":"203.0.113.20"})"), secondHandshake, secondRequest);

        QSignalSpy fetchSpy(&controller, &coredeck::ApplicationController::proxyFetchFinished);
        controller.fetchThroughInstance(101, firstId, QStringLiteral("http://one.invalid/check"), QStringLiteral("{}"));
        controller.fetchThroughInstance(202, secondId, QStringLiteral("http://two.invalid/check"), QStringLiteral("{}"));
        QTRY_COMPARE_WITH_TIMEOUT(fetchSpy.count(), 2, 8000);

        QMap<int, QString> responseByRequest;
        for (const auto& arguments : fetchSpy) {
            QCOMPARE(arguments.at(1).toBool(), true);
            QCOMPARE(arguments.at(2).toInt(), 200);
            responseByRequest.insert(arguments.at(0).toInt(), arguments.at(3).toString());
        }
        QVERIFY(responseByRequest.value(101).contains(QStringLiteral("198.51.100.10")));
        QVERIFY(responseByRequest.value(202).contains(QStringLiteral("203.0.113.20")));
        QVERIFY(firstHandshake && firstRequest);
        QVERIFY(secondHandshake && secondRequest);
    }

void ApplicationControllerImportTests::rejectsOutboundWithNonSelectableDialerDependency() {
        coredeck::ApplicationController controller;
        QTest::qWait(100);
        QSignalSpy profileSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.addProfile();
        QCoreApplication::processEvents();
        QVERIFY(profileSpy.count() > 0);
        const auto profiles = controller.profiles();
        QVERIFY(!profiles.isEmpty());
        const QString profileId = profiles.last().toMap().value(QStringLiteral("id")).toString();
        QVERIFY(!profileId.isEmpty());

        const QByteArray json = R"({
            "outbounds": [
                {
                    "tag": "proxy",
                    "protocol": "vless",
                    "settings": {
                        "vnext": [{
                            "address": "proxy.example.net",
                            "port": 443,
                            "users": [{"id": "00000000-0000-4000-8000-000000000001", "encryption": "none"}]
                        }]
                    },
                    "streamSettings": {
                        "sockopt": {"dialerProxy": "direct"}
                    }
                },
                {"tag": "direct", "protocol": "freedom", "settings": {}}
            ]
        })";

        QSignalSpy operationSpy(&controller, &coredeck::ApplicationController::operationCompleted);
        controller.importXrayConfig(profileId, QString::fromUtf8(json));
        QCOMPARE(operationSpy.count(), 1);
        QVERIFY(!operationSpy.takeFirst().at(0).toBool());
        QVERIFY(controller.getProfileServers(profileId).isEmpty());
    }

void ApplicationControllerImportTests::importsXrayConfigWithChainDependencies() {
        // Create ApplicationController (this will initialize the database)
        coredeck::ApplicationController controller;

        // Wait for initialization
        QTest::qWait(100);

        // Create a profile first
        QSignalSpy profileSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.addProfile();
        QCoreApplication::processEvents();
        // Signal is emitted synchronously, so check count directly
        QVERIFY2(profileSpy.count() > 0, "addProfile did not emit operationCompleted signal");
        QCOMPARE(profileSpy.first().at(0).toBool(), true);
        QVERIFY(profileSpy.first().at(1).toString().contains("Profile"));

        // Get the created profile ID - find the newly created profile (last one by name)
        const auto profiles = controller.profiles();
        QVERIFY2(!profiles.isEmpty(), "No profiles after addProfile");
        const QString profileId = profiles.last().toMap().value("id").toString();
        QVERIFY(!profileId.isEmpty());

        // Create an Xray config with dialerProxy chain: dialer -> proxy
        const QString xrayConfig = R"({
            "dns": {
                "tag":"dns-module",
                "servers":[
                    {"address":"223.5.5.5","tag":"direct-dns-1"},
                    {"address":"https://dns.alidns.com/dns-query","tag":"direct-dns-2"}
                ]
            },
            "inbounds": [{"tag":"socks","protocol":"mixed","listen":"127.0.0.1","port":1080}],
            "routing": {"domainStrategy": "IPIfNonMatch", "rules": [
                {"type":"field","inboundTag":["socks"],"domain":["domain:proxy.example"],"outboundTag":"proxy"},
                {"type":"field","inboundTag":["socks"],"domain":["domain:direct.example"],"outboundTag":"direct"},
                {"type":"field","inboundTag":["direct-dns-1","direct-dns-2"],"outboundTag":"direct"},
                {"type":"field","inboundTag":["dns-module"],"outboundTag":"proxy"},
                {"type":"field","domain":["domain:blocked.example"],"outboundTag":"block"}
            ]},
            "outbounds": [
                {
                    "tag": "dialer",
                    "protocol": "socks",
                    "settings": {
                        "servers": [{
                            "address": "127.0.0.1",
                            "port": 1080
                        }]
                    }
                },
                {
                    "tag": "proxy",
                    "protocol": "vless",
                    "settings": {
                        "vnext": [{
                            "address": "example.com",
                            "port": 443,
                            "users": [{
                                "id": "11111111-1111-4111-8111-111111111111",
                                "flow": "xtls-rprx-vision"
                            }]
                        }]
                    },
                    "streamSettings": {
                        "network": "tcp",
                        "security": "tls",
                        "sockopt": {
                            "dialerProxy": "dialer"
                        },
                        "tlsSettings": {
                            "serverName": "example.com"
                        }
                    }
                },
                {"tag":"direct","protocol":"freedom","settings":{}},
                {"tag":"block","protocol":"blackhole","settings":{}}
            ]
        })";

        // Import the Xray config
        QSignalSpy importSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.importXrayConfig(profileId, xrayConfig);
        QCoreApplication::processEvents();
        QVERIFY2(importSpy.count() > 0, "importXrayConfig did not emit operationCompleted signal");

        // Check the result message
        const auto importArgs = importSpy.takeFirst();
        QVERIFY(importArgs[0].toBool()); // success
        const QString message = importArgs[1].toString();
        qDebug() << "Import message:" << message;
        QVERIFY(message.contains("Imported 2 server(s)"));
        QVERIFY(message.contains("created 1 chain(s)"));
        bool profileNetworkSettingsPersisted = false;
        for (const auto& profileVar : controller.profiles()) {
            const QVariantMap profileMap = profileVar.toMap();
            if (profileMap.value(QStringLiteral("id")).toString() == profileId) {
                const auto importedDns = QJsonDocument::fromJson(profileMap.value(QStringLiteral("dnsJson")).toString().toUtf8()).object();
                const auto importedRouting = QJsonDocument::fromJson(profileMap.value(QStringLiteral("routingRulesJson")).toString().toUtf8()).object();
                profileNetworkSettingsPersisted =
                    importedDns.value(QStringLiteral("servers")).toArray().size() == 2 &&
                    importedDns.value(QStringLiteral("tag")).toString() == QStringLiteral("dns-module") &&
                    importedRouting.value(QStringLiteral("domainStrategy")).toString() == QStringLiteral("IPIfNonMatch") &&
                    importedRouting.value(QStringLiteral("rules")).toArray().size() == 5 &&
                    importedRouting.value(QStringLiteral("rules")).toArray().at(0).toObject()
                        .value(QStringLiteral("inboundTag")).toArray().at(0).toString() == QStringLiteral("socks-in") &&
                    importedRouting.value(QStringLiteral("rules")).toArray().at(0).toObject()
                        .value(QStringLiteral("inboundTag")).toArray().at(1).toString() == QStringLiteral("http-in") &&
                    importedRouting.value(QStringLiteral("rules")).toArray().at(1).toObject()
                        .value(QStringLiteral("outboundTag")).toString() == QStringLiteral("direct") &&
                    importedRouting.value(QStringLiteral("rules")).toArray().at(2).toObject()
                        .value(QStringLiteral("inboundTag")).toArray().at(0).toString() == QStringLiteral("direct-dns-1") &&
                    importedRouting.value(QStringLiteral("rules")).toArray().at(2).toObject()
                        .value(QStringLiteral("inboundTag")).toArray().at(1).toString() == QStringLiteral("direct-dns-2") &&
                    importedRouting.value(QStringLiteral("rules")).toArray().at(2).toObject()
                        .value(QStringLiteral("outboundTag")).toString() == QStringLiteral("direct") &&
                    importedRouting.value(QStringLiteral("rules")).toArray().at(3).toObject()
                        .value(QStringLiteral("inboundTag")).toArray().at(0).toString() == QStringLiteral("dns-module") &&
                    importedRouting.value(QStringLiteral("rules")).toArray().at(3).toObject()
                        .value(QStringLiteral("outboundTag")).toString() == QStringLiteral("proxy") &&
                    importedRouting.value(QStringLiteral("rules")).toArray().at(4).toObject()
                        .value(QStringLiteral("outboundTag")).toString() == QStringLiteral("block");
                break;
            }
        }
        QVERIFY(profileNetworkSettingsPersisted);

        // Verify servers were created
        const auto servers = controller.getProfileServers(profileId);
        QCOMPARE(servers.size(), 3); // 2 servers + 1 chain

        // Find the chain server
        int chainCount = 0;
        int regularServerCount = 0;
        QString importedChainId;
        for (const auto& serverVar : servers) {
            const auto serverMap = serverVar.toMap();
            if (serverMap.value("protocol").toString() == "chain") {
                chainCount++;
                importedChainId = serverMap.value(QStringLiteral("id")).toString();
                const auto settings = QJsonDocument::fromJson(
                    serverMap.value("settingsJson").toString().toUtf8()).object();
                const auto serverIds = settings.value("serverIds").toArray();
                QCOMPARE(serverIds.size(), 2);
                // First hop should be dialer (socks), second should be proxy (vless)
                QVERIFY(!serverIds[0].toString().isEmpty());
                QVERIFY(!serverIds[1].toString().isEmpty());
            } else {
                regularServerCount++;
            }
        }
        QCOMPARE(chainCount, 1);
        QCOMPARE(regularServerCount, 2);
        QVERIFY(!importedChainId.isEmpty());

        int selectionPort = 42000;
        for (; selectionPort < 44000; selectionPort += 2) {
            QTcpServer socksProbe, httpProbe, apiProbe;
            if (socksProbe.listen(QHostAddress::LocalHost, static_cast<quint16>(selectionPort)) &&
                httpProbe.listen(QHostAddress::LocalHost, static_cast<quint16>(selectionPort + 1)) &&
                apiProbe.listen(QHostAddress::LocalHost, static_cast<quint16>(selectionPort + 20000))) {
                socksProbe.close(); httpProbe.close(); apiProbe.close();
                break;
            }
        }
        QVERIFY(selectionPort < 44000);
        controller.createInstanceWithSettingsFromUi(QStringLiteral("Imported chain selection"),
            QStringLiteral("xray"), selectionPort, selectionPort + 1, profileId, QString(), 1, false);
        QString importedInstanceId;
        for (const auto& instanceVar : controller.instances()) {
            const QVariantMap instanceMap = instanceVar.toMap();
            if (instanceMap.value(QStringLiteral("name")).toString() ==
                QStringLiteral("Imported chain selection")) {
                importedInstanceId = instanceMap.value(QStringLiteral("id")).toString();
                break;
            }
        }
        QVERIFY(!importedInstanceId.isEmpty());
        bool instanceInheritedProfileNetworkSettings = false;
        for (const auto& instanceVar : controller.instances()) {
            const QVariantMap instanceMap = instanceVar.toMap();
            if (instanceMap.value(QStringLiteral("id")).toString() == importedInstanceId) {
                const auto inheritedDns = QJsonDocument::fromJson(instanceMap.value(QStringLiteral("dns")).toString().toUtf8()).object();
                const auto inheritedRules = QJsonDocument::fromJson(instanceMap.value(QStringLiteral("routingRules")).toString().toUtf8()).array();
                const auto inheritedOptions = QJsonDocument::fromJson(instanceMap.value(QStringLiteral("options")).toString().toUtf8()).object();
                const QJsonArray inheritedDnsServers = inheritedDns.value(QStringLiteral("servers")).toArray();
                instanceInheritedProfileNetworkSettings =
                    inheritedDns.value(QStringLiteral("tag")).toString() == QStringLiteral("dns-module") &&
                    inheritedDnsServers.size() == 2 &&
                    inheritedDnsServers.at(0).toObject().value(QStringLiteral("tag")).toString() == QStringLiteral("direct-dns-1") &&
                    inheritedDnsServers.at(1).toObject().value(QStringLiteral("tag")).toString() == QStringLiteral("direct-dns-2") &&
                    inheritedRules.size() == 5 &&
                    inheritedRules.at(2).toObject().value(QStringLiteral("inboundTag")).toArray().at(0).toString() == QStringLiteral("direct-dns-1") &&
                    inheritedRules.at(3).toObject().value(QStringLiteral("inboundTag")).toArray().at(0).toString() == QStringLiteral("dns-module") &&
                    inheritedOptions.value(QStringLiteral("domainStrategy")).toString() == QStringLiteral("IPIfNonMatch");
                break;
            }
        }
        QVERIFY(instanceInheritedProfileNetworkSettings);
        QVERIFY(controller.selectServerForInstanceFromUi(importedInstanceId, importedChainId));
        bool selectedChainPersisted = false;
        for (const auto& instanceVar : controller.instances()) {
            const QVariantMap instanceMap = instanceVar.toMap();
            if (instanceMap.value(QStringLiteral("id")).toString() == importedInstanceId) {
                selectedChainPersisted =
                    instanceMap.value(QStringLiteral("serverId")).toString() == importedChainId;
                break;
            }
        }
        QVERIFY(selectedChainPersisted);

        // Verify the actual persisted imported records can be reloaded and
        // converted back into a native Xray chain without flattening credentials.
        QMap<QString, coredeck::Server> serversById;
        QList<coredeck::Server> importedServerList;
        QString chainSettingsJson;
        for (const auto& serverVar : servers) {
            const QVariantMap serverMap = serverVar.toMap();
            coredeck::Server server;
            server.id = QUuid(serverMap.value(QStringLiteral("id")).toString());
            server.profileId = QUuid(profileId);
            server.name = serverMap.value(QStringLiteral("name")).toString();
            server.protocol = serverMap.value(QStringLiteral("protocol")).toString();
            server.address = serverMap.value(QStringLiteral("address")).toString();
            server.port = static_cast<quint16>(serverMap.value(QStringLiteral("port")).toUInt());
            server.settingsJson = serverMap.value(QStringLiteral("settingsJson")).toString();
            server.enabled = serverMap.value(QStringLiteral("enabled")).toBool();
            serversById.insert(server.id.toString(QUuid::WithoutBraces), server);
            importedServerList.append(server);
            if (server.protocol == QStringLiteral("chain"))
                chainSettingsJson = server.settingsJson;
        }
        QVERIFY(!chainSettingsJson.isEmpty());
        const QJsonArray orderedIds = QJsonDocument::fromJson(chainSettingsJson.toUtf8())
            .object().value(QStringLiteral("serverIds")).toArray();
        QList<coredeck::Server> orderedHops;
        for (const QJsonValue& value : orderedIds) {
            const QString id = value.toString();
            QVERIFY(serversById.contains(id));
            orderedHops.append(serversById.value(id));
        }
        QCOMPARE(orderedHops.size(), 2);

        coredeck::Instance instance;
        instance.name = QStringLiteral("Imported chain build");
        instance.socksPort = 10813;
        instance.httpPort = 10814;
        const auto selectedChain = serversById.value(importedChainId);
        const auto chainResolution = coredeck::resolveChainServers(importedServerList, selectedChain);
        QVERIFY2(chainResolution.ok(), qPrintable(chainResolution.error));
        QCOMPARE(chainResolution.servers.size(), 2);

        const auto generated = coredeck::XrayConfigBuilder().build(instance, chainResolution.servers);
        QVERIFY2(generated.ok, qPrintable(generated.error));

        // Selecting the imported dependent outbound directly must also retain
        // its dial-through hop rather than emitting a dangling original tag.
        coredeck::Server importedExit;
        for (const auto& server : importedServerList) {
            if (server.protocol == QStringLiteral("vless")) {
                importedExit = server;
                break;
            }
        }
        QVERIFY(!importedExit.id.isNull());
        const auto directResolution = coredeck::resolveChainServers(importedServerList, importedExit);
        QVERIFY2(directResolution.ok(), qPrintable(directResolution.error));
        QCOMPARE(directResolution.servers.size(), 2);
        const auto directGenerated = coredeck::XrayConfigBuilder().build(instance, directResolution.servers);
        QVERIFY2(directGenerated.ok, qPrintable(directGenerated.error));
        const QJsonArray directOutbounds = directGenerated.document.object().value(QStringLiteral("outbounds")).toArray();
        QCOMPARE(directOutbounds.first().toObject().value(QStringLiteral("streamSettings")).toObject()
            .value(QStringLiteral("sockopt")).toObject().value(QStringLiteral("dialerProxy")).toString(),
            QStringLiteral("chain-0"));
        const QJsonArray generatedOutbounds = generated.document.object()
            .value(QStringLiteral("outbounds")).toArray();
        QCOMPARE(generatedOutbounds.size() >= 2, true);
        const QJsonObject primary = generatedOutbounds.first().toObject();
        QCOMPARE(primary.value(QStringLiteral("protocol")).toString(), QStringLiteral("vless"));
        QCOMPARE(primary.value(QStringLiteral("settings")).toObject()
            .value(QStringLiteral("vnext")).toArray().first().toObject()
            .value(QStringLiteral("users")).toArray().first().toObject()
            .value(QStringLiteral("id")).toString(),
            QStringLiteral("11111111-1111-4111-8111-111111111111"));
        QCOMPARE(primary.value(QStringLiteral("streamSettings")).toObject()
            .value(QStringLiteral("sockopt")).toObject()
            .value(QStringLiteral("dialerProxy")).toString(), QStringLiteral("chain-0"));
        QCOMPARE(generatedOutbounds.at(1).toObject()
            .value(QStringLiteral("protocol")).toString(), QStringLiteral("socks"));

        // If a real Xray binary is supplied by the developer/CI environment,
        // validate this exact generated chain with Xray's own config parser.
        const QString xrayExecutable = qEnvironmentVariable("COREDECK_XRAY_EXECUTABLE");
        if (!xrayExecutable.isEmpty()) {
            QTemporaryFile configFile(QDir::tempPath() +
                QStringLiteral("/coredeck-xray-config-XXXXXX.json"));
            QVERIFY(configFile.open());
            const QString configPath = configFile.fileName();
            QVERIFY(configFile.write(generated.document.toJson(QJsonDocument::Indented)) > 0);
            QVERIFY(configFile.flush());
            configFile.close();

            QProcess xray;
            xray.start(xrayExecutable, {QStringLiteral("run"), QStringLiteral("-test"),
                                         QStringLiteral("-config"), configPath});
            QVERIFY2(xray.waitForStarted(3000), qPrintable(xray.errorString()));
            QVERIFY2(xray.waitForFinished(10000), qPrintable(xray.errorString()));
            const QString xrayOutput = QString::fromUtf8(xray.readAllStandardOutput() + xray.readAllStandardError());
            QVERIFY2(xray.exitStatus() == QProcess::NormalExit && xray.exitCode() == 0,
                     qPrintable(xrayOutput));
        }
    }

void ApplicationControllerImportTests::importsXrayConfigWithoutDependencies() {
        // Create ApplicationController
        coredeck::ApplicationController controller;
        QTest::qWait(100);

        // Create a profile
        QSignalSpy profileSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.addProfile();
        QCoreApplication::processEvents();
        QVERIFY2(profileSpy.count() > 0, "addProfile did not emit operationCompleted signal");
        QCOMPARE(profileSpy.first().at(0).toBool(), true);

        // Get the created profile ID - find the newly created profile (last one by name)
        const auto profiles = controller.profiles();
        QVERIFY2(!profiles.isEmpty(), "No profiles after addProfile");
        const QString profileId = profiles.last().toMap().value("id").toString();
        QVERIFY(!profileId.isEmpty());

        // Create an Xray config WITHOUT dialerProxy dependencies
        const QString xrayConfig = R"({
            "outbounds": [
                {
                    "tag": "proxy1",
                    "protocol": "vless",
                    "settings": {
                        "vnext": [{
                            "address": "server1.com",
                            "port": 443,
                            "users": [{"id": "11111111-1111-4111-8111-111111111111"}]
                        }]
                    }
                },
                {
                    "tag": "proxy2",
                    "protocol": "vmess",
                    "settings": {
                        "vnext": [{
                            "address": "server2.com",
                            "port": 8080,
                            "users": [{"id": "22222222-2222-4222-8222-222222222222"}]
                        }]
                    }
                }
            ]
        })";

        // Import the Xray config
        QSignalSpy importSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.importXrayConfig(profileId, xrayConfig);
        QCoreApplication::processEvents();
        QVERIFY2(importSpy.count() > 0, "importXrayConfig did not emit operationCompleted signal");

        const auto importArgs = importSpy.takeFirst();
        QVERIFY(importArgs[0].toBool());
        const QString message = importArgs[1].toString();
        qDebug() << "Import message:" << message;
        QVERIFY(message.contains("Imported 2 server(s)"));
        QVERIFY(!message.contains("created")); // No chains should be created

        // Verify servers were created (no chain)
        const auto servers = controller.getProfileServers(profileId);
        QCOMPARE(servers.size(), 2);

        for (const auto& serverVar : servers) {
            const auto serverMap = serverVar.toMap();
            QVERIFY(serverMap.value("protocol").toString() != "chain");
        }
    }

void ApplicationControllerImportTests::importsXrayConfigWithMultipleChains() {
        // Create ApplicationController
        coredeck::ApplicationController controller;
        QTest::qWait(100);

        // Create a profile
        QSignalSpy profileSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.addProfile();
        QCoreApplication::processEvents();
        QVERIFY2(profileSpy.count() > 0, "addProfile did not emit operationCompleted signal");
        QCOMPARE(profileSpy.first().at(0).toBool(), true);

        // Get the created profile ID - find the newly created profile (last one by name)
        const auto profiles = controller.profiles();
        QVERIFY2(!profiles.isEmpty(), "No profiles after addProfile");
        const QString profileId = profiles.last().toMap().value("id").toString();
        QVERIFY(!profileId.isEmpty());

        // Create an Xray config with TWO independent chains
        const QString xrayConfig = R"({
            "outbounds": [
                {
                    "tag": "dialer1",
                    "protocol": "socks",
                    "settings": {"servers": [{"address": "127.0.0.1", "port": 1080}]}
                },
                {
                    "tag": "proxy1",
                    "protocol": "vless",
                    "settings": {
                        "vnext": [{
                            "address": "server1.com",
                            "port": 443,
                            "users": [{"id": "11111111-1111-4111-8111-111111111111"}]
                        }]
                    },
                    "streamSettings": {"sockopt": {"dialerProxy": "dialer1"}}
                },
                {
                    "tag": "dialer2",
                    "protocol": "http",
                    "settings": {"servers": [{"address": "127.0.0.1", "port": 8080}]}
                },
                {
                    "tag": "proxy2",
                    "protocol": "trojan",
                    "settings": {
                        "servers": [{
                            "address": "server2.com",
                            "port": 443,
                            "password": "pwd"
                        }]
                    },
                    "streamSettings": {"sockopt": {"dialerProxy": "dialer2"}}
                },
                {
                    "tag": "standalone",
                    "protocol": "shadowsocks",
                    "settings": {
                        "servers": [{
                            "address": "server3.com",
                            "port": 8388,
                            "method": "aes-256-gcm",
                            "password": "pwd"
                        }]
                    }
                }
            ]
        })";

        // Import the Xray config
        QSignalSpy importSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.importXrayConfig(profileId, xrayConfig);
        QCoreApplication::processEvents();
        QVERIFY2(importSpy.count() > 0, "importXrayConfig did not emit operationCompleted signal");

        const auto importArgs = importSpy.takeFirst();
        if (!importArgs[0].toBool()) {
            qDebug() << "Import FAILED:" << importArgs[1].toString();
        }
        QVERIFY(importArgs[0].toBool());
        const QString message = importArgs[1].toString();
        qDebug() << "Import message:" << message;
        QVERIFY(message.contains("Imported 5 server(s)"));
        QVERIFY(message.contains("created 2 chain(s)"));

        // Verify servers: 5 regular + 2 chains = 7 total
        const auto servers = controller.getProfileServers(profileId);
        QCOMPARE(servers.size(), 7);

        int chainCount = 0;
        for (const auto& serverVar : servers) {
            const auto serverMap = serverVar.toMap();
            if (serverMap.value("protocol").toString() == "chain") {
                chainCount++;
            }
        }
        QCOMPARE(chainCount, 2);
    }

void ApplicationControllerImportTests::importsBothShadowsocksDialerSettingsShapesAndValidatesWithXray() {
        coredeck::ApplicationController controller;
        QTest::qWait(100);

        QSignalSpy profileSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.addProfile();
        QCoreApplication::processEvents();
        QVERIFY(profileSpy.count() > 0);
        QVERIFY(profileSpy.last().at(0).toBool());

        const auto profiles = controller.profiles();
        QVERIFY(!profiles.isEmpty());
        const QString profileId = profiles.last().toMap().value(QStringLiteral("id")).toString();
        QVERIFY(!profileId.isEmpty());

        // These are sanitized copies of the two Shadowsocks JSON layouts used
        // by the working v2rayN/Xray examples: the modern flat settings object
        // and the older settings.servers[] object. Both dial through a SOCKS
        // outbound and must become selectable CoreDeck Chain records.
        const QString xrayConfig = QStringLiteral(R"({
            "log":{"loglevel":"warning"},
            "dns":{"servers":["1.1.1.1","8.8.8.8"]},
            "inbounds":[{
                "tag":"socks","port":4208,"listen":"127.0.0.1","protocol":"mixed",
                "settings":{"auth":"noauth","udp":true}
            }],
            "outbounds":[
                {
                    "tag":"proxy-flat","protocol":"shadowsocks",
                    "settings":{
                        "address":"198.51.100.10","port":443,
                        "method":"aes-128-gcm","password":"fixture-flat-secret","level":1
                    },
                    "streamSettings":{
                        "network":"raw",
                        "sockopt":{"dialerProxy":"chain-proxy-1"}
                    }
                },
                {
                    "tag":"proxy-array","protocol":"shadowsocks",
                    "settings":{"servers":[{
                        "address":"198.51.100.20","port":8443,
                        "method":"chacha20-ietf-poly1305","password":"fixture-array-secret"
                    }]},
                    "streamSettings":{
                        "sockopt":{"dialerProxy":"chain-proxy-1"}
                    }
                },
                {
                    "tag":"chain-proxy-1","protocol":"socks",
                    "settings":{"address":"127.0.0.1","port":10810},
                    "streamSettings":{"network":"raw"}
                },
                {"tag":"direct","protocol":"freedom","settings":{}},
                {"tag":"block","protocol":"blackhole","settings":{}}
            ],
            "routing":{
                "domainStrategy":"IPIfNonMatch",
                "rules":[{"type":"field","inboundTag":["socks"],"outboundTag":"proxy-flat"}]
            }
        })");

        QSignalSpy importSpy(&controller, SIGNAL(operationCompleted(bool,QString)));
        controller.importXrayConfig(profileId, xrayConfig);
        QCoreApplication::processEvents();
        QVERIFY(importSpy.count() > 0);
        QVERIFY2(importSpy.last().at(0).toBool(),
                 qPrintable(importSpy.last().at(1).toString()));

        const auto serverValues = controller.getProfileServers(profileId);
        QCOMPARE(serverValues.size(), 5);

        QList<coredeck::Server> importedServers;
        QList<coredeck::Server> importedChains;
        for (const auto& value : serverValues) {
            const QVariantMap map = value.toMap();
            coredeck::Server server;
            server.id = QUuid(map.value(QStringLiteral("id")).toString());
            server.profileId = QUuid(profileId);
            server.name = map.value(QStringLiteral("name")).toString();
            server.protocol = map.value(QStringLiteral("protocol")).toString();
            server.address = map.value(QStringLiteral("address")).toString();
            server.port = static_cast<quint16>(map.value(QStringLiteral("port")).toUInt());
            server.settingsJson = map.value(QStringLiteral("settingsJson")).toString();
            server.enabled = map.value(QStringLiteral("enabled")).toBool();
            importedServers.append(server);
            if (server.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0)
                importedChains.append(server);
        }
        QCOMPARE(importedChains.size(), 2);

        const QString xrayExecutable = qEnvironmentVariable("COREDECK_XRAY_EXECUTABLE");
        for (const coredeck::Server& chain : importedChains) {
            const auto resolution = coredeck::resolveChainServers(importedServers, chain);
            QVERIFY2(resolution.ok(), qPrintable(resolution.error));
            QCOMPARE(resolution.servers.size(), 2);
            QCOMPARE(resolution.servers.at(0).protocol, QStringLiteral("socks"));
            QCOMPARE(resolution.servers.at(1).protocol, QStringLiteral("shadowsocks"));

            coredeck::Instance instance;
            instance.name = chain.name;
            instance.socksPort = 32080;
            instance.httpPort = 32081;
            instance.profileId = QUuid(profileId);
            instance.serverId = chain.id;
            const auto generated = coredeck::XrayConfigBuilder().build(instance, resolution.servers);
            QVERIFY2(generated.ok, qPrintable(generated.error));

            const QJsonArray outbounds = generated.document.object()
                .value(QStringLiteral("outbounds")).toArray();
            QCOMPARE(outbounds.at(0).toObject().value(QStringLiteral("protocol")).toString(),
                     QStringLiteral("shadowsocks"));
            QCOMPARE(outbounds.at(0).toObject().value(QStringLiteral("streamSettings")).toObject()
                .value(QStringLiteral("sockopt")).toObject()
                .value(QStringLiteral("dialerProxy")).toString(), QStringLiteral("chain-0"));
            QCOMPARE(outbounds.at(1).toObject().value(QStringLiteral("protocol")).toString(),
                     QStringLiteral("socks"));

            const QJsonObject rawSettings = outbounds.at(0).toObject()
                .value(QStringLiteral("settings")).toObject();
            const QString password = rawSettings.value(QStringLiteral("password")).toString();
            const QJsonArray shadowServers = rawSettings.value(QStringLiteral("servers")).toArray();
            if (!shadowServers.isEmpty()) {
                QCOMPARE(shadowServers.first().toObject().value(QStringLiteral("password")).toString(),
                         QStringLiteral("fixture-array-secret"));
            } else {
                QCOMPARE(password, QStringLiteral("fixture-flat-secret"));
            }

            // CI pins an official Xray binary and supplies this variable. Run
            // Xray's own parser against the exact generated configs, not only
            // CoreDeck's JSON-shape validator.
            if (!xrayExecutable.isEmpty()) {
                QTemporaryFile configFile(QDir::tempPath() +
                    QStringLiteral("/coredeck-shadowsocks-chain-XXXXXX.json"));
                QVERIFY(configFile.open());
                const QByteArray bytes = generated.document.toJson(QJsonDocument::Indented);
                QCOMPARE(configFile.write(bytes), static_cast<qint64>(bytes.size()));
                QVERIFY(configFile.flush());
                const QString configPath = configFile.fileName();
                configFile.close();

                QProcess xray;
                xray.start(xrayExecutable, {QStringLiteral("run"), QStringLiteral("-test"),
                                             QStringLiteral("-config"), configPath});
                QVERIFY2(xray.waitForStarted(3000), qPrintable(xray.errorString()));
                QVERIFY2(xray.waitForFinished(10000), qPrintable(xray.errorString()));
                const QString output = QString::fromUtf8(
                    xray.readAllStandardOutput() + xray.readAllStandardError());
                QVERIFY2(xray.exitStatus() == QProcess::NormalExit && xray.exitCode() == 0,
                         qPrintable(output));
            }
        }
    }

QTEST_GUILESS_MAIN(ApplicationControllerImportTests)
