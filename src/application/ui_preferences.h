#pragma once

#include <QString>

class QSettings;

namespace coredeck {

// Persistent, non-secret application UI preferences. Keeping this value object
// outside ApplicationController makes settings policy independently testable.
struct UiPreferences final {
    int themeMode{0};
    bool toolbarVisible{true};
    bool followSystem{false};
    int toolbarStyle{0};
    QString activeProfileId;
    QString focusedInstanceId;

    static UiPreferences load(const QSettings& settings);
    void save(QSettings& settings) const;
};

} // namespace coredeck
