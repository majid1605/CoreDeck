#include "application/ui_preferences.h"

#include <QSettings>

namespace coredeck {

UiPreferences UiPreferences::load(const QSettings& settings)
{
    UiPreferences preferences;
    preferences.themeMode = qBound(0, settings.value(QStringLiteral("ui/themeMode"), 0).toInt(), 2);
    preferences.toolbarVisible = settings.value(QStringLiteral("ui/toolbarVisible"), true).toBool();
    preferences.followSystem = settings.value(QStringLiteral("followSystem"),
        settings.value(QStringLiteral("appearance/followSystem"), false)).toBool();
    preferences.toolbarStyle = qBound(0, settings.value(QStringLiteral("ui/toolbarStyle"), 0).toInt(), 3);
    preferences.activeProfileId = settings.value(QStringLiteral("activeProfileId")).toString();
    preferences.focusedInstanceId = settings.value(QStringLiteral("focusedInstanceId")).toString();
    return preferences;
}

void UiPreferences::save(QSettings& settings) const
{
    settings.setValue(QStringLiteral("ui/themeMode"), qBound(0, themeMode, 2));
    settings.setValue(QStringLiteral("ui/toolbarVisible"), toolbarVisible);
    settings.setValue(QStringLiteral("followSystem"), followSystem);
    settings.setValue(QStringLiteral("ui/toolbarStyle"), qBound(0, toolbarStyle, 3));
    settings.setValue(QStringLiteral("activeProfileId"), activeProfileId);
    settings.setValue(QStringLiteral("focusedInstanceId"), focusedInstanceId);
    settings.sync();
}

} // namespace coredeck
