#include "ui/application_controller.h"

#include <QGuiApplication>
#include <QPalette>

namespace coredeck {

// New property getters
// ========================================================================

bool ApplicationController::focusedInstanceRunning() const {
    if (focusedInstanceId_.isEmpty()) return false;
    const auto instanceOpt = findManagedInstance(QUuid(focusedInstanceId_));
    if (!instanceOpt.has_value()) return false;
    const Instance* runtime = instanceRegistry_->find(instanceOpt->id);
    return runtime && runtime->state == InstanceState::Running;
}

QString ApplicationController::focusedInstanceId() const {
    return focusedInstanceId_;
}

QString ApplicationController::focusedInstanceName() const {
    if (focusedInstanceId_.isEmpty()) return {};
    const auto instanceOpt = findManagedInstance(QUuid(focusedInstanceId_));
    return instanceOpt.has_value() ? instanceOpt->name : QString();
}

QString ApplicationController::focusedInstanceCore() const {
    if (focusedInstanceId_.isEmpty()) return {};
    const auto instanceOpt = findManagedInstance(QUuid(focusedInstanceId_));
    if (!instanceOpt.has_value()) return {};
    return instanceOpt->coreType == CoreType::Xray ? QStringLiteral("xray") : (instanceOpt->coreType == CoreType::Concord ? QStringLiteral("concord") : QStringLiteral("singbox"));
}

int ApplicationController::focusedInstanceSocksPort() const {
    if (focusedInstanceId_.isEmpty()) return 0;
    const auto instanceOpt = findManagedInstance(QUuid(focusedInstanceId_));
    return instanceOpt.has_value() ? instanceOpt->socksPort : 0;
}

int ApplicationController::focusedInstanceHttpPort() const {
    if (focusedInstanceId_.isEmpty()) return 0;
    const auto instanceOpt = findManagedInstance(QUuid(focusedInstanceId_));
    return instanceOpt.has_value() ? instanceOpt->httpPort : 0;
}

QString ApplicationController::focusedInstanceState() const {
    if (focusedInstanceId_.isEmpty()) return QStringLiteral("Stopped");
    const auto instanceOpt = findManagedInstance(QUuid(focusedInstanceId_));
    if (!instanceOpt.has_value()) return QStringLiteral("Stopped");
    const Instance* runtime = instanceRegistry_->find(instanceOpt->id);
    if (!runtime) return QStringLiteral("Stopped");
    switch (runtime->state) {
        case InstanceState::Running: return QStringLiteral("Running");
        case InstanceState::Starting: return QStringLiteral("Starting");
        case InstanceState::Stopping: return QStringLiteral("Stopping");
        case InstanceState::Failed: return QStringLiteral("Failed");
        default: return QStringLiteral("Stopped");
    }
}

int ApplicationController::stoppedInstancesCount() const {
    auto instances = instanceRepository_->all();
    int count = 0;
    for (const auto& instance : instances) {
        const Instance* regInstance = instanceRegistry_->find(instance.id);
        if (!regInstance || regInstance->state == InstanceState::Stopped) {
            count++;
        }
    }
    return count;
}

int ApplicationController::runningInstancesCount() const {
    auto instances = instanceRepository_->all();
    int count = 0;
    for (const auto& instance : instances) {
        const Instance* regInstance = instanceRegistry_->find(instance.id);
        if (regInstance && regInstance->state == InstanceState::Running) {
            count++;
        }
    }
    return count;
}

bool ApplicationController::xrayReady() const {
    return isCoreInstalled(0);
}

bool ApplicationController::singboxReady() const {
    return isCoreInstalled(1);
}

QString ApplicationController::currentTheme() const {
    return settings_->value("appearance/theme", "graphite").toString();
}

QString ApplicationController::currentAccent() const {
    return settings_->value("appearance/accent", "blue").toString();
}

bool ApplicationController::followSystem() const {
    return followSystem_;
}

bool ApplicationController::systemPrefersLight() const {
    const QPalette systemPalette = QGuiApplication::palette();
    return systemPalette.color(QPalette::Window).lightness() >= 128;
}

QString ApplicationController::selectedProfileName() const {
    if (activeProfileId_.isEmpty()) return QString();
    QUuid profileUuid(activeProfileId_);
    auto profiles = profileRepository_->profiles();
    for (const auto& profile : profiles) {
        if (profile.id == profileUuid) {
            return profile.name;
        }
    }
    return QString();
}

QVariantList ApplicationController::selectedProfileServers() const {
    if (activeProfileId_.isEmpty()) return {};
    QUuid profileUuid(activeProfileId_);
    auto servers = profileRepository_->servers(profileUuid);
    reportProfileReadError();
    QVariantList result;
    for (const auto& server : servers) {
        result.append(prepareServerMap(server));
    }
    return result;
}

QString ApplicationController::configEditorJson() const {
    return configEditorText_;
}

bool ApplicationController::configEditorValid() const {
    return configEditorValid_;
}

QString ApplicationController::configEditorStatus() const {
    return configEditorStatus_;
}

bool ApplicationController::configEditorCoreValid() const {
    return configEditorCoreValid_;
}

QString ApplicationController::configEditorCoreStatus() const {
    return configEditorCoreStatus_;
}

bool ApplicationController::configEditorPortsFree() const {
    return configEditorPortsFree_;
}

QString ApplicationController::configEditorPortsStatus() const {
    return configEditorPortsStatus_;
}

bool ApplicationController::configEditorChainValid() const {
    return configEditorChainValid_;
}

QString ApplicationController::configEditorChainStatus() const {
    return configEditorChainStatus_;
}

QVariantMap ApplicationController::configEditorOutline() const {
    return configEditorOutline_;
}

QVariantMap ApplicationController::appSettings() const {
    QVariantMap map;
    map["uiScale"] = settings_->value("appearance/uiScale", 100).toInt();
    map["density"] = settings_->value("appearance/density", "comfortable").toString();
    map["cornerRadius"] = settings_->value("appearance/cornerRadius", 12).toInt();
    map["codeFont"] = settings_->value("appearance/codeFont", "JetBrains Mono").toString();
    map["followSystem"] = followSystem_;
    map["accentColor"] = settings_->value("appearance/accentColor", settings_->value("appearance/accent", "blue")).toString();
    map["themePreset"] = settings_->value("appearance/themePreset", "graphite").toString();
    map["customTokensJson"] = settings_->value("appearance/customTokensJson", "{}").toString();
    map["uiFont"] = settings_->value("appearance/uiFont", "Inter").toString();
    return map;
}

// ========================================================================

} // namespace coredeck
