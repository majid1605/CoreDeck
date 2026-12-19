#include "infrastructure/storage_paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QStandardPaths>
#include <QSettings>

namespace coredeck {
namespace {
QString portableDataOverride() {
    return qEnvironmentVariable("COREDECK_PORTABLE_DATA_DIR").trimmed();
}

QString executableDirectory() {
    return QCoreApplication::applicationDirPath();
}
}

bool StoragePaths::isPortableMode() {
    if (!portableDataOverride().isEmpty())
        return true;
    const QDir appDir(executableDirectory());
    if (QFileInfo::exists(appDir.filePath(QStringLiteral("portable.mode"))))
        return true;
    return QFileInfo::exists(appDir.filePath(QStringLiteral("../portable.mode")));
}

void StoragePaths::configureSettings() {
    if (!isPortableMode())
        return;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
        QDir(dataDirectory()).filePath(QStringLiteral("settings")));
}

QString StoragePaths::dataDirectory() {
    QString root = portableDataOverride();
    if (root.isEmpty() && isPortableMode()) {
        const QDir appDir(executableDirectory());
        const QString adjacentMarker = appDir.filePath(QStringLiteral("portable.mode"));
        root = QFileInfo::exists(adjacentMarker)
            ? appDir.filePath(QStringLiteral("data"))
            : appDir.filePath(QStringLiteral("../data"));
    }
    if (root.isEmpty())
        root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

    const QString absolute = QDir::cleanPath(QFileInfo(root).absoluteFilePath());
    QDir().mkpath(absolute);
#ifdef Q_OS_UNIX
    QFile::setPermissions(absolute, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
#endif
    return absolute;
}

QString StoragePaths::instanceDirectory(const QUuid& instanceId) {
    if (instanceId.isNull())
        return {};
    const QString path = QDir(dataDirectory()).filePath(
        QStringLiteral("instances/") + instanceId.toString(QUuid::WithoutBraces));
    QDir().mkpath(path);
#ifdef Q_OS_UNIX
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
#endif
    return path;
}

QString StoragePaths::torServiceDirectory() {
    const QString path = QDir(dataDirectory()).filePath(QStringLiteral("tor"));
    QDir().mkpath(path);
#ifdef Q_OS_UNIX
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
#endif
    return path;
}

} // namespace coredeck
