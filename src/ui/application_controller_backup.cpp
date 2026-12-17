#include "ui/application_controller.h"
#include "infrastructure/storage_paths.h"

#include <QDateTime>
#include <QDir>

namespace coredeck {

void ApplicationController::backupData() {
    QString dir = getBackupDirectory();
    QDir().mkpath(dir);

    QString fileName = QString("coredeck-backup-%1.sqlite").arg(QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz"));
    QString filePath = QDir(dir).filePath(fileName);

    QString error;
    if (performBackup(filePath, &error)) {
        emit operationCompleted(true, "Backup saved to " + filePath);
    } else {
        emit operationCompleted(false, "Backup failed: " + error);
    }
}

void ApplicationController::restoreData() {
    // Emit signal for QML to show the restore file dialog
    emit restoreRequested();
}

bool ApplicationController::restoreDataFromFile(const QString& filePath) {
    if (filePath.isEmpty()) {
        emit operationCompleted(false, "No backup file selected");
        return false;
    }

    QString error;
    if (performRestore(filePath, &error)) {
        emit operationCompleted(true, "Backup restored successfully from " + filePath);
        return true;
    } else {
        emit operationCompleted(false, "Restore failed: " + error);
        return false;
    }
}

} // namespace coredeck
