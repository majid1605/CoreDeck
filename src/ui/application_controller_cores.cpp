#include "ui/application_controller.h"

#include "core/core_release_manager.h"
#include "core/singbox_runtime_info.h"
#include "infrastructure/storage_paths.h"

#include <QCoreApplication>
#include <QByteArray>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStringList>

namespace coredeck {
namespace {

void storeSingBoxLxVerification(QSettings* settings, const QString& executablePath,
                               const SingBoxRuntimeInfo& runtime)
{
    if (!settings || !runtime.valid || !runtime.singBoxLx) return;
    const QFileInfo file(executablePath);
    settings->setValue(QStringLiteral("cores/singBoxLxVerifiedPath"), file.canonicalFilePath());
    settings->setValue(QStringLiteral("cores/singBoxLxVerifiedSize"), file.size());
    settings->setValue(QStringLiteral("cores/singBoxLxVerifiedMtime"),
                       file.lastModified().toUTC().toMSecsSinceEpoch());
    settings->setValue(QStringLiteral("cores/singBoxLxVerifiedVersion"), runtime.version);
    settings->setValue(QStringLiteral("cores/singBoxLxVerifiedBuildTags"), runtime.buildTags);
}

bool singBoxLxVerificationMatches(QSettings* settings, const QString& executablePath)
{
    if (!settings) return false;
    const QFileInfo file(executablePath);
    if (!file.isFile()) return false;
#ifndef Q_OS_WIN
    if (!file.isExecutable()) return false;
#endif
    return settings->value(QStringLiteral("cores/singBoxLxVerifiedPath")).toString() == file.canonicalFilePath() &&
        settings->value(QStringLiteral("cores/singBoxLxVerifiedSize")).toLongLong() == file.size() &&
        settings->value(QStringLiteral("cores/singBoxLxVerifiedMtime")).toLongLong() ==
            file.lastModified().toUTC().toMSecsSinceEpoch();
}

} // namespace

QString ApplicationController::getManagedCorePath(int coreType) const {
    const QString customKey = coreType == 0 ? QStringLiteral("cores/xrayPath")
        : coreType == 1 ? QStringLiteral("cores/singBoxPath")
        : coreType == 3 ? QStringLiteral("cores/concordPath")
        : coreType == 4 ? QStringLiteral("cores/singBoxLxPath") : QStringLiteral("cores/torPath");
    const QString customPath = settings_->value(customKey).toString().trimmed();
    if (!customPath.isEmpty() && QFileInfo::exists(customPath)) return customPath;
    if (coreType == 3) {
        const QString environmentPath = qEnvironmentVariable("COREDECK_CONCORD_PATH").trimmed();
        if (!environmentPath.isEmpty() && QFileInfo::exists(environmentPath)) {
            const QFileInfo environmentInfo(environmentPath);
            const QString canonical = environmentInfo.canonicalFilePath();
            return canonical.isEmpty() ? environmentInfo.absoluteFilePath() : canonical;
        }
    }
    if (coreType == 0 || coreType == 1 || coreType == 4) {
        const QByteArray environmentKey = coreType == 0 ? QByteArrayLiteral("COREDECK_XRAY_PATH")
            : coreType == 1 ? QByteArrayLiteral("COREDECK_SINGBOX_PATH")
                            : QByteArrayLiteral("COREDECK_SINGBOX_LX_PATH");
        const QString environmentPath = qEnvironmentVariable(environmentKey.constData()).trimmed();
        if (!environmentPath.isEmpty() && QFileInfo::exists(environmentPath)) {
            const QFileInfo environmentInfo(environmentPath);
            const QString canonical = environmentInfo.canonicalFilePath();
            return canonical.isEmpty() ? environmentInfo.absoluteFilePath() : canonical;
        }
    }
    if (coreType == 2) {
        QString torPath = QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("cores/tor/tor"));
#ifdef Q_OS_WIN
        torPath += QStringLiteral(".exe");
#endif
        return torPath;
    }
    const QDir appDirectory(QCoreApplication::applicationDirPath());
    const QString buildCores = appDirectory.absoluteFilePath(QStringLiteral("../cores"));
    const QString presetBuildCores = appDirectory.absoluteFilePath(QStringLiteral("../../cores"));
    const QString portableCores = appDirectory.absoluteFilePath(QStringLiteral("cores"));
    QString path;
    if (QFileInfo(buildCores).isDir()) path = buildCores;
    else if (QFileInfo(presetBuildCores).isDir()) path = presetBuildCores;
    else if (QFileInfo(portableCores).isDir()) path = portableCores;
    else path = StoragePaths::dataDirectory() + QStringLiteral("/cores");
    if (coreType == 0) path += "/xray";
    else if (coreType == 1) path += "/sing-box";
    else if (coreType == 3) path += "/concord";
    else if (coreType == 4) path += "/sing-box-lx/sing-box";
    else path += "/tor/tor";
#ifdef Q_OS_WIN
    path += ".exe";
#endif
    return path;
}

bool ApplicationController::isCoreInstalled(int coreType) const {
    const QFileInfo binary(getManagedCorePath(coreType));
    if (!binary.exists() || !binary.isFile()) return false;
#ifdef Q_OS_WIN
    return binary.suffix().compare(QStringLiteral("exe"), Qt::CaseInsensitive) == 0;
#else
    return binary.isExecutable();
#endif
}


void ApplicationController::installCore(int coreType) {
    const QString destinationDir = coreType == 2
        ? QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("cores/tor"))
        : QFileInfo(getManagedCorePath(coreType)).absolutePath();
    if (!QDir().mkpath(destinationDir)) {
        emit operationCompleted(false, QStringLiteral("Cannot create the managed core directory."));
        return;
    }
    QString installedVersion;
    QString error;
    bool success = false;
    if (coreType == 2)
        success = CoreReleaseManager::installTorExpertBundle(destinationDir, &installedVersion, &error);
    else if (coreType == 0 || coreType == 1)
        success = CoreReleaseManager::installLatest(static_cast<CoreType>(coreType), destinationDir, &installedVersion, &error);
    else if (coreType == 4)
        success = CoreReleaseManager::installLatestSingBoxLx(destinationDir, &installedVersion, &error);
    else
        error = QStringLiteral("Unsupported core type.");
    if (success) {
        if (coreType == 0) {
            const bool customPath = !settings_->value(QStringLiteral("cores/xrayPath")).toString().trimmed().isEmpty();
            settings_->setValue(customPath ? QStringLiteral("cores/xrayCustomVersion")
                                           : QStringLiteral("cores/xrayInstalledVersion"), installedVersion);
        } else if (coreType == 1) {
            const bool customPath = !settings_->value(QStringLiteral("cores/singBoxPath")).toString().trimmed().isEmpty();
            settings_->setValue(customPath ? QStringLiteral("cores/singBoxCustomVersion")
                                           : QStringLiteral("cores/singBoxInstalledVersion"), installedVersion);
        } else if (coreType == 4) {
            const QString installedPath = getManagedCorePath(4);
            const SingBoxRuntimeInfo runtime = SingBoxRuntimeInfo::probe(installedPath);
            if (!runtime.valid || !runtime.singBoxLx) {
                settings_->remove(QStringLiteral("cores/useSingBoxLx"));
                settings_->remove(QStringLiteral("cores/singBoxLxVerifiedPath"));
                settings_->sync();
                emit operationCompleted(false, QStringLiteral("sing-box-lx was downloaded but failed CoreDeck's runtime verification: %1").arg(runtime.error));
                return;
            }
            settings_->setValue(QStringLiteral("cores/singBoxLxInstalledVersion"), runtime.version);
            settings_->setValue(QStringLiteral("cores/singBoxLxPath"), installedPath);
            storeSingBoxLxVerification(settings_, installedPath, runtime);
        }
        if (coreType == 2) {
            settings_->setValue(QStringLiteral("cores/torInstalledVersion"), installedVersion);
            settings_->setValue(QStringLiteral("cores/torVersion"), installedVersion);
            // The managed Tor bundle owns its transports; do not retain paths
            // from an older manually configured installation.
            for (const QString& key : {
                     QStringLiteral("lyrebird"), QStringLiteral("obfs4"), QStringLiteral("snowflake"),
                     QStringLiteral("webtunnel"), QStringLiteral("meek_lite"),
                     QStringLiteral("conjure"), QStringLiteral("dnstt")}) {
                settings_->remove(QStringLiteral("cores/torTransportPaths/") + key);
                settings_->remove(QStringLiteral("cores/torTransportVersions/") + key);
            }
            settings_->remove(QStringLiteral("cores/torPath"));
#ifdef Q_OS_WIN
            const QString transportSuffix = QStringLiteral(".exe");
#else
            const QString transportSuffix;
#endif
            const QString transportDirectory = QDir(destinationDir).filePath(QStringLiteral("pluggable_transports"));
            auto readTransportVersion = [&](const QString& executableName) {
                const QString executable = QDir(transportDirectory).filePath(executableName + transportSuffix);
                if (!QFileInfo(executable).isFile()) return QString();
                QProcess probe;
                probe.setProgram(executable);
                probe.setArguments({QStringLiteral("--version")});
                probe.setWorkingDirectory(destinationDir);
                QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
#ifndef Q_OS_WIN
                QStringList loaderPaths{destinationDir};
                const QString oldLoaderPath = environment.value(QStringLiteral("LD_LIBRARY_PATH"));
                if (!oldLoaderPath.isEmpty()) loaderPaths.append(oldLoaderPath.split(QLatin1Char(':'), Qt::SkipEmptyParts));
                environment.insert(QStringLiteral("LD_LIBRARY_PATH"), loaderPaths.join(QLatin1Char(':')));
#endif
                probe.setProcessEnvironment(environment);
                probe.start();
                if (!probe.waitForStarted(1500)) return QString();
                if (!probe.waitForFinished(2000)) {
                    probe.kill();
                    probe.waitForFinished(500);
                    return QString();
                }
                QString output = QString::fromUtf8(probe.readAllStandardOutput()).trimmed();
                if (output.isEmpty()) output = QString::fromUtf8(probe.readAllStandardError()).trimmed();
                return output.section(QLatin1Char('\n'), 0, 0).trimmed();
            };
            settings_->setValue(QStringLiteral("cores/torTransportVersions/lyrebird"), readTransportVersion(QStringLiteral("lyrebird")));
            settings_->setValue(QStringLiteral("cores/torTransportVersions/conjure"), readTransportVersion(QStringLiteral("conjure-client")));
            settings_->setValue(QStringLiteral("cores/torTransportVersions/dnstt"), readTransportVersion(QStringLiteral("dnstt-client")));
            settings_->sync();
        }
        settings_->sync();
        emit operationCompleted(true, QStringLiteral("Core/dependencies installed: %1").arg(installedVersion));
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, QStringLiteral("Core installation failed: ") + error);
    }
}

QVariantMap ApplicationController::getCoreStatus() const {
    QVariantMap status;
    QString xrayPath = StoragePaths::dataDirectory() + "/cores/xray";
    QString singBoxPath = StoragePaths::dataDirectory() + "/cores/sing-box";

#ifdef Q_OS_WIN
    xrayPath += ".exe";
    singBoxPath += ".exe";
#endif

    xrayPath = getManagedCorePath(0);
    singBoxPath = getManagedCorePath(1);
    const QString torPath = getManagedCorePath(2);
    status["xrayInstalled"] = isCoreInstalled(0);
    status["singBoxInstalled"] = isCoreInstalled(1);
    status["singBoxLxInstalled"] = isCoreInstalled(4);
    status["singBoxLxPath"] = getManagedCorePath(4);
    status["singBoxLxVersion"] = settings_->value(QStringLiteral("cores/singBoxLxInstalledVersion"), QStringLiteral("Unknown")).toString();
    status["singBoxLxVerified"] = singBoxLxVerificationMatches(settings_, status["singBoxLxPath"].toString());
    status["singBoxLxVerifiedVersion"] = settings_->value(QStringLiteral("cores/singBoxLxVerifiedVersion")).toString();
    status["singBoxLxBuildTags"] = settings_->value(QStringLiteral("cores/singBoxLxVerifiedBuildTags")).toStringList();
    status["useSingBoxLx"] = settings_->value(QStringLiteral("cores/useSingBoxLx"), false).toBool();
    status["concordInstalled"] = isCoreInstalled(3);
    status["concordPath"] = getManagedCorePath(3);
    status["torInstalled"] = isCoreInstalled(2);
    status["xrayPath"] = xrayPath;
    status["singBoxPath"] = singBoxPath;
    status["torPath"] = torPath;
    const bool customXrayPath = !settings_->value(QStringLiteral("cores/xrayPath")).toString().trimmed().isEmpty();
    const bool customSingBoxPath = !settings_->value(QStringLiteral("cores/singBoxPath")).toString().trimmed().isEmpty();
    const QString xrayVersion = settings_->value(
        customXrayPath ? QStringLiteral("cores/xrayCustomVersion") : QStringLiteral("cores/xrayInstalledVersion")).toString().trimmed();
    const QString singBoxVersion = settings_->value(
        customSingBoxPath ? QStringLiteral("cores/singBoxCustomVersion") : QStringLiteral("cores/singBoxInstalledVersion")).toString().trimmed();
    status["xrayVersion"] = xrayVersion.isEmpty() ? (customXrayPath ? QStringLiteral("Custom") : QStringLiteral("Unknown")) : xrayVersion;
    status["singBoxVersion"] = singBoxVersion.isEmpty() ? (customSingBoxPath ? QStringLiteral("Custom") : QStringLiteral("Unknown")) : singBoxVersion;
    status["torVersion"] = settings_->value(QStringLiteral("cores/torVersion"),
        settings_->value(QStringLiteral("cores/torInstalledVersion"), QStringLiteral("Unknown"))).toString();
    status["lyrebirdVersion"] = settings_->value(QStringLiteral("cores/torTransportVersions/lyrebird"), QString()).toString();
    status["conjureVersion"] = settings_->value(QStringLiteral("cores/torTransportVersions/conjure"), QString()).toString();
    status["dnsttVersion"] = settings_->value(QStringLiteral("cores/torTransportVersions/dnstt"), QString()).toString();
    QVariantMap torTransports;
    const QString configuredTorPath = getManagedCorePath(2);
    const QDir torBundleDirectory = QFileInfo(configuredTorPath).absoluteDir();
    const QDir transportDir = torBundleDirectory.filePath(QStringLiteral("pluggable_transports"));
    const QDir managedTransportDir(QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("cores/tor/transports")));
    auto resolveTransport = [&](const QString& key, const QStringList& candidates) {
        QString found = settings_->value(QStringLiteral("cores/torTransportPaths/") + key).toString().trimmed();
        if (!found.isEmpty() && (!QFileInfo(found).isFile()
#ifndef Q_OS_WIN
            || !QFileInfo(found).isExecutable()
#endif
            )) found.clear();
        for (const QString& candidate : candidates) {
            if (!found.isEmpty()) break;
#ifdef Q_OS_WIN
            const QString executable = candidate + QStringLiteral(".exe");
#else
            const QString executable = candidate;
#endif
            const QStringList paths{transportDir.filePath(executable), managedTransportDir.filePath(executable)};
            for (const QString& path : paths) {
                if (QFileInfo(path).isFile() && QFileInfo(path).isExecutable()) { found = path; break; }
            }
        }
        return found;
    };
    QString lyrebirdPath = settings_->value(QStringLiteral("cores/torTransportPaths/lyrebird")).toString().trimmed();
    if (!lyrebirdPath.isEmpty() && (!QFileInfo(lyrebirdPath).isFile()
#ifndef Q_OS_WIN
        || !QFileInfo(lyrebirdPath).isExecutable()
#endif
        )) lyrebirdPath.clear();
    if (lyrebirdPath.isEmpty()) {
        for (const QString& legacy : {QStringLiteral("obfs4"), QStringLiteral("snowflake"),
                                      QStringLiteral("webtunnel"), QStringLiteral("meek_lite")}) {
            lyrebirdPath = settings_->value(QStringLiteral("cores/torTransportPaths/") + legacy).toString().trimmed();
            if (!lyrebirdPath.isEmpty()) break;
        }
    }
    if (lyrebirdPath.isEmpty()) {
#ifdef Q_OS_WIN
        const QString lyrebirdName = QStringLiteral("lyrebird.exe");
#else
        const QString lyrebirdName = QStringLiteral("lyrebird");
#endif
        for (const QString& path : {transportDir.filePath(lyrebirdName), managedTransportDir.filePath(lyrebirdName)}) {
            if (QFileInfo(path).isFile() && QFileInfo(path).isExecutable()) { lyrebirdPath = path; break; }
        }
    }
    torTransports.insert(QStringLiteral("lyrebird"), lyrebirdPath);
    for (const QString& protocol : {QStringLiteral("obfs4"), QStringLiteral("snowflake"),
                                    QStringLiteral("webtunnel"), QStringLiteral("meek_lite")})
        torTransports.insert(protocol, lyrebirdPath);
    torTransports.insert(QStringLiteral("conjure"), resolveTransport(QStringLiteral("conjure"), {QStringLiteral("conjure-client")}));
    torTransports.insert(QStringLiteral("dnstt"), resolveTransport(QStringLiteral("dnstt"), {QStringLiteral("dnstt-client")}));
    status["torTransports"] = torTransports;
    status["torEnabledTransports"] = settings_->value(QStringLiteral("cores/torEnabledTransports"),
        QStringList{QStringLiteral("obfs4"), QStringLiteral("snowflake"), QStringLiteral("webtunnel"),
                    QStringLiteral("meek_lite"), QStringLiteral("conjure"), QStringLiteral("dnstt")}).toStringList();
    return status;
}


void ApplicationController::setCustomCorePathFromUi(int coreType, const QUrl& fileUrl) {
    if (coreType < 0 || coreType > 4) { emit operationCompleted(false, QStringLiteral("Unsupported core type")); return; }
    if (coreType == 2) {
        emit operationCompleted(false, QStringLiteral("Tor must be imported as a complete Expert Bundle from Core Manager; selecting only its executable is disabled."));
        return;
    }
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.toString();
    const QFileInfo binary(path);
    if (!binary.exists() || !binary.isFile()) { emit operationCompleted(false, QStringLiteral("Selected core binary does not exist")); return; }
#ifndef Q_OS_WIN
    if (!binary.isExecutable()) { emit operationCompleted(false, QStringLiteral("Selected file is not executable")); return; }
#endif
    const QString canonicalPath = binary.canonicalFilePath();
    if (canonicalPath.isEmpty()) { emit operationCompleted(false, QStringLiteral("Cannot resolve the selected core file path")); return; }
    SingBoxRuntimeInfo lxRuntime;
    if (coreType == 4) {
        lxRuntime = SingBoxRuntimeInfo::probe(canonicalPath);
        if (!lxRuntime.valid || !lxRuntime.singBoxLx) {
            emit operationCompleted(false, QStringLiteral("Selected binary is not the pinned, build-tag-verified sing-box-lx runtime: %1")
                .arg(lxRuntime.error));
            return;
        }
    }
    const QString otherCoreKey = coreType == 0 ? QStringLiteral("cores/singBoxPath")
        : coreType == 1 ? QStringLiteral("cores/xrayPath")
        : coreType == 4 ? QStringLiteral("cores/singBoxPath") : QString();
    const QString otherPath = otherCoreKey.isEmpty() ? QString() : QFileInfo(settings_->value(otherCoreKey).toString()).canonicalFilePath();
    if (!otherPath.isEmpty() && otherPath == canonicalPath) {
        emit operationCompleted(false, QStringLiteral("Xray and sing-box cannot use the same executable file"));
        return;
    }
    const QString key = coreType == 0 ? QStringLiteral("cores/xrayPath")
        : coreType == 1 ? QStringLiteral("cores/singBoxPath")
        : coreType == 4 ? QStringLiteral("cores/singBoxLxPath") : QStringLiteral("cores/concordPath");
    settings_->setValue(key, canonicalPath);
    if (coreType < 2)
        settings_->remove(coreType == 0 ? QStringLiteral("cores/xrayCustomVersion")
                                        : QStringLiteral("cores/singBoxCustomVersion"));
    if (coreType == 4) {
        settings_->setValue(QStringLiteral("cores/singBoxLxInstalledVersion"), lxRuntime.version);
        storeSingBoxLxVerification(settings_, canonicalPath, lxRuntime);
    }
    settings_->sync();
    emit operationCompleted(true, QStringLiteral("Core binary path saved"));
    emitUiDataChanged();
}

void ApplicationController::clearCustomCorePathFromUi(int coreType) {
    if (coreType < 0 || coreType > 4 || coreType == 2) {
        emit operationCompleted(false, QStringLiteral("Select Xray, sing-box, sing-box-lx or Concord."));
        return;
    }
    const QString key = coreType == 0 ? QStringLiteral("cores/xrayPath")
        : coreType == 1 ? QStringLiteral("cores/singBoxPath")
        : coreType == 4 ? QStringLiteral("cores/singBoxLxPath") : QStringLiteral("cores/concordPath");
    settings_->remove(key);
    if (coreType < 2)
        settings_->remove(coreType == 0 ? QStringLiteral("cores/xrayCustomVersion")
                                        : QStringLiteral("cores/singBoxCustomVersion"));
    if (coreType == 4) {
        const QString managedPath = getManagedCorePath(4);
        const SingBoxRuntimeInfo runtime = SingBoxRuntimeInfo::probe(managedPath);
        if (runtime.valid && runtime.singBoxLx) {
            settings_->setValue(QStringLiteral("cores/singBoxLxInstalledVersion"), runtime.version);
            storeSingBoxLxVerification(settings_, managedPath, runtime);
        } else {
            settings_->remove(QStringLiteral("cores/useSingBoxLx"));
            settings_->remove(QStringLiteral("cores/singBoxLxVerifiedPath"));
            settings_->remove(QStringLiteral("cores/singBoxLxVerifiedSize"));
            settings_->remove(QStringLiteral("cores/singBoxLxVerifiedMtime"));
            settings_->remove(QStringLiteral("cores/singBoxLxVerifiedVersion"));
            settings_->remove(QStringLiteral("cores/singBoxLxVerifiedBuildTags"));
        }
    }
    settings_->sync();
    emit operationCompleted(true, QStringLiteral("Custom core path cleared; CoreDeck will use its managed path."));
    emitUiDataChanged();
}


void ApplicationController::setSingBoxLxEnabledFromUi(bool enabled) {
    if (enabled) {
        const QString executable = getManagedCorePath(4);
        const SingBoxRuntimeInfo runtime = SingBoxRuntimeInfo::probe(executable);
        if (!runtime.valid || !runtime.singBoxLx) {
            emit operationCompleted(false, QStringLiteral("Cannot select sing-box-lx: the configured binary does not match the pinned version and required build tags. %1")
                .arg(runtime.error));
            return;
        }
        settings_->setValue(QStringLiteral("cores/singBoxLxInstalledVersion"), runtime.version);
        storeSingBoxLxVerification(settings_, executable, runtime);
    }
    settings_->setValue(QStringLiteral("cores/useSingBoxLx"), enabled);
    settings_->sync();
    emit operationCompleted(true, enabled
        ? QStringLiteral("sing-box-lx selected for new sing-box Instance starts.")
        : QStringLiteral("Upstream sing-box selected for new Instance starts."));
    emitUiDataChanged();
}


} // namespace coredeck
