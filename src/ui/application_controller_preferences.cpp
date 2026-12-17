#include "ui/application_controller.h"
#include "application/ui_preferences.h"

#include <algorithm>

namespace coredeck {

void ApplicationController::loadSettings() {
    const UiPreferences preferences = UiPreferences::load(*settings_);
    themeMode_ = preferences.themeMode;
    toolbarVisible_ = preferences.toolbarVisible;
    followSystem_ = preferences.followSystem;
    toolbarStyle_ = preferences.toolbarStyle;
    activeProfileId_ = preferences.activeProfileId;
    focusedInstanceId_ = preferences.focusedInstanceId;

    const auto availableProfiles = profileRepository_->profiles();
    const bool activeProfileExists = std::any_of(availableProfiles.cbegin(), availableProfiles.cend(),
        [&](const Profile& profile) { return profile.id.toString(QUuid::WithoutBraces) == activeProfileId_; });
    if (!activeProfileExists)
        activeProfileId_ = availableProfiles.isEmpty() ? QString() : availableProfiles.first().id.toString(QUuid::WithoutBraces);

    const auto availableInstances = instanceRepository_->all();
    const bool focusedInstanceExists = std::any_of(availableInstances.cbegin(), availableInstances.cend(),
        [&](const Instance& instance) { return instance.id.toString(QUuid::WithoutBraces) == focusedInstanceId_; });
    if (!focusedInstanceExists)
        focusedInstanceId_ = availableInstances.isEmpty() ? QString() : availableInstances.first().id.toString(QUuid::WithoutBraces);
}

void ApplicationController::setAppearancePreferenceFromUi(const QString& key, const QVariant& value) {
    if (key == QStringLiteral("followSystem")) {
        followSystem_ = value.toBool();
    } else if (key == QStringLiteral("toolbarVisible")) {
        toolbarVisible_ = value.toBool();
    } else if (key == QStringLiteral("toolbarStyle")) {
        const QString style = value.toString();
        if (style == QStringLiteral("iconOnly") || style == QStringLiteral("0"))
            toolbarStyle_ = 0;
        else if (style == QStringLiteral("textOnly") || style == QStringLiteral("1"))
            toolbarStyle_ = 1;
        else if (style == QStringLiteral("iconAndText") || style == QStringLiteral("2") || style == QStringLiteral("3"))
            toolbarStyle_ = 2;
        else {
            emit operationCompleted(false, QStringLiteral("Unsupported toolbar style."));
            return;
        }
    } else if (key == QStringLiteral("themeMode")) {
        bool ok = false;
        const int mode = value.toInt(&ok);
        if (!ok || mode < 0 || mode > 2) {
            emit operationCompleted(false, QStringLiteral("Theme mode must be between 0 and 2."));
            return;
        }
        themeMode_ = mode;
    } else {
        emit operationCompleted(false, QStringLiteral("Unknown appearance preference: %1").arg(key));
        return;
    }
    saveSettings();
    emit operationCompleted(true, QStringLiteral("Appearance preference saved"));
    emitUiDataChanged();
}

void ApplicationController::saveSettings() {
    UiPreferences preferences;
    preferences.themeMode = themeMode_;
    preferences.toolbarVisible = toolbarVisible_;
    preferences.followSystem = followSystem_;
    preferences.toolbarStyle = toolbarStyle_;
    preferences.activeProfileId = activeProfileId_;
    preferences.focusedInstanceId = focusedInstanceId_;
    preferences.save(*settings_);
}

} // namespace coredeck
