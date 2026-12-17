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
