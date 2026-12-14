#pragma once

#include <QString>
#include <QUuid>

namespace coredeck {

// Resolves the writable data root for both portable and installed deployments.
// Portable mode is explicit: COREDECK_PORTABLE_DATA_DIR takes precedence, then
// a portable.mode marker next to the executable or its parent launcher folder.
// Otherwise Qt's per-user
// AppDataLocation is used.
class StoragePaths final {
public:
    [[nodiscard]] static QString dataDirectory();
    [[nodiscard]] static QString instanceDirectory(const QUuid& instanceId);
    [[nodiscard]] static QString torServiceDirectory();
    [[nodiscard]] static bool isPortableMode();
    static void configureSettings();
};

} // namespace coredeck
