#include "ui/application_controller.h"
#include "infrastructure/storage_paths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QTextStream>

namespace coredeck {

static QString readLastLinesFromFile(const QString& filePath, int maxLines) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }
    
    QStringList lines;
    QTextStream in(&file);
    while (!in.atEnd()) {
        lines.append(in.readLine());
        if (lines.size() > maxLines) {
            lines.removeFirst();
        }
    }
    return lines.join("\n");
}

QString ApplicationController::getInstanceLogs(const QUuid& instanceId, int maxLines) const {
    const auto service = torServiceRepository_ ? torServiceRepository_->load() : std::nullopt;
    const QString base = service && service->id == instanceId
        ? StoragePaths::torServiceDirectory() : StoragePaths::instanceDirectory(instanceId);
    return readLastLinesFromFile(base + "/logs/core.log", maxLines);
}

QString ApplicationController::getAccessLogs(const QUuid& instanceId, int maxLines) const {
    const auto service = torServiceRepository_ ? torServiceRepository_->load() : std::nullopt;
    const QString base = service && service->id == instanceId
        ? StoragePaths::torServiceDirectory() : StoragePaths::instanceDirectory(instanceId);
    return readLastLinesFromFile(base + "/logs/access.log", maxLines);
}

QString ApplicationController::getAppLogs(int maxLines) const {
    QString logPath = StoragePaths::dataDirectory() + "/logs/app.log";
    return readLastLinesFromFile(logPath, maxLines);
}


QString ApplicationController::getInstanceLogsFromUi(const QString& instanceId, int maxLines) const {
    return getInstanceLogs(QUuid(instanceId), maxLines);
}

QString ApplicationController::getAccessLogsFromUi(const QString& instanceId, int maxLines) const {
    return getAccessLogs(QUuid(instanceId), maxLines);
}

QString ApplicationController::getAppLogsFromUi(int maxLines) const {
    return getAppLogs(maxLines);
}

void ApplicationController::clearLogsFromUi(const QString& instanceId, const QString& tab) {
    QString path;
    if (tab == QStringLiteral("Access log")) {
        if (instanceId.isEmpty()) { emit operationCompleted(false, QStringLiteral("Select an instance before clearing its access log")); return; }
        const auto service = torServiceRepository_ ? torServiceRepository_->load() : std::nullopt;
        const QString base = service && service->id == QUuid(instanceId) ? StoragePaths::torServiceDirectory() : StoragePaths::instanceDirectory(QUuid(instanceId));
        path = base + QStringLiteral("/logs/access.log");
    } else if (tab == QStringLiteral("CoreDeck events") || instanceId.isEmpty()) {
        path = StoragePaths::dataDirectory() + QStringLiteral("/logs/app.log");
    } else {
        const auto service = torServiceRepository_ ? torServiceRepository_->load() : std::nullopt;
        const QString base = service && service->id == QUuid(instanceId) ? StoragePaths::torServiceDirectory() : StoragePaths::instanceDirectory(QUuid(instanceId));
        path = base + QStringLiteral("/logs/core.log");
    }
    QFile file(path);
    if (!file.exists()) { emit operationCompleted(true, QStringLiteral("There are no log entries to clear")); return; }
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) { emit operationCompleted(false, QStringLiteral("Unable to clear log file: %1").arg(file.errorString())); return; }
    file.close();
    emit operationCompleted(true, QStringLiteral("Log cleared"));
    emitUiDataChanged();
}

void ApplicationController::exportLogsFromUi(const QString& instanceId, const QString& tab, const QUrl& fileUrl) {
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : QString();
    if (path.isEmpty()) { emit operationCompleted(false, QStringLiteral("Choose a local file to export logs")); return; }
    QString contents;
    if (tab == QStringLiteral("Access log")) {
        if (instanceId.isEmpty()) { emit operationCompleted(false, QStringLiteral("Select an instance before exporting its access log")); return; }
        contents = getAccessLogsFromUi(instanceId, 50000);
    } else if (tab == QStringLiteral("CoreDeck events") || instanceId.isEmpty()) {
        contents = getAppLogsFromUi(50000);
    } else {
        contents = getInstanceLogsFromUi(instanceId, 50000);
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) { emit operationCompleted(false, QStringLiteral("Unable to export logs: %1").arg(file.errorString())); return; }
    const QByteArray data = contents.toUtf8();
    if (file.write(data) != data.size() || !file.commit()) { emit operationCompleted(false, QStringLiteral("Unable to finish log export: %1").arg(file.errorString())); return; }
    emit operationCompleted(true, QStringLiteral("Logs exported"));
}


} // namespace coredeck
