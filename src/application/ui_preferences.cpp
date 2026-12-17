#include "application/ui_preferences.h"

#include <QSettings>

namespace coredeck {

namespace {
constexpr int CurrentUiSettingsVersion = 2;

void migrateSettings(QSettings& settings)
{
    int version = settings.value(QStringLiteral("ui/settingsVersion"), 0).toInt();
    if (version < 1) {
        const auto migrateKey = [&settings](const QString& legacy, const QString& current) {
            if (!settings.contains(current) && settings.contains(legacy))
                settings.setValue(current, settings.value(legacy));
        };
        migrateKey(QStringLiteral("themeMode"), QStringLiteral("ui/themeMode"));
        migrateKey(QStringLiteral("toolbarVisible"), QStringLiteral("ui/toolbarVisible"));
        migrateKey(QStringLiteral("toolbarStyle"), QStringLiteral("ui/toolbarStyle"));
        migrateKey(QStringLiteral("appearance/followSystem"), QStringLiteral("followSystem"));
        version = 1;
    }
    if (version < 2) {
        // Normalize legacy appearance values once. load() still clamps all
        // numeric enums on every read so corrupted settings remain harmless.
        settings.setValue(QStringLiteral("ui/settingsVersion"), 2);
    }
    settings.sync();
}
} // namespace

UiPreferences UiPreferences::load(QSettings& settings)
{
    migrateSettings(settings);
    UiPreferences preferences;
    preferences.themeMode = qBound(0, settings.value(QStringLiteral("ui/themeMode"), 0).toInt(), 2);
    preferences.toolbarVisible = settings.value(QStringLiteral("ui/toolbarVisible"), true).toBool();
    preferences.followSystem = settings.value(QStringLiteral("followSystem"), false).toBool();
    preferences.toolbarStyle = qBound(0, settings.value(QStringLiteral("ui/toolbarStyle"), 0).toInt(), 3);
    preferences.activeProfileId = settings.value(QStringLiteral("activeProfileId")).toString();
    preferences.focusedInstanceId = settings.value(QStringLiteral("focusedInstanceId")).toString();
    return preferences;
}

void UiPreferences::save(QSettings& settings) const
{
    settings.setValue(QStringLiteral("ui/settingsVersion"), CurrentUiSettingsVersion);
    settings.setValue(QStringLiteral("ui/themeMode"), qBound(0, themeMode, 2));
    settings.setValue(QStringLiteral("ui/toolbarVisible"), toolbarVisible);
    settings.setValue(QStringLiteral("followSystem"), followSystem);
    settings.setValue(QStringLiteral("ui/toolbarStyle"), qBound(0, toolbarStyle, 3));
    settings.setValue(QStringLiteral("activeProfileId"), activeProfileId);
    settings.setValue(QStringLiteral("focusedInstanceId"), focusedInstanceId);
    settings.sync();
}

} // namespace coredeck
