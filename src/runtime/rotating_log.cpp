#include "runtime/rotating_log.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>

namespace coredeck {

bool RotatingLog::append(const QString& path, const QString& record,
                         qint64 maxBytes, int backupCount, QString* error) {
    const auto fail = [error](const QString& message) {
        if (error) *error = message;
        return false;
    };
    if (path.trimmed().isEmpty() || maxBytes < 1 || backupCount < 0)
        return fail(QStringLiteral("Invalid log path or rotation limits."));

    const QFileInfo info(path);
    if (!QDir().mkpath(info.absolutePath()))
        return fail(QStringLiteral("Could not create the log directory."));

    const QByteArray bytes = record.toUtf8();
    if (backupCount > 0 && info.exists() && info.size() > 0 &&
        info.size() + bytes.size() > maxBytes) {
        const QString oldest = path + QLatin1Char('.') + QString::number(backupCount);
        if (QFileInfo::exists(oldest) && !QFile::remove(oldest))
            return fail(QStringLiteral("Could not remove the oldest rotated log."));
        for (int index = backupCount; index >= 2; --index) {
            const QString from = path + QLatin1Char('.') + QString::number(index - 1);
            const QString to = path + QLatin1Char('.') + QString::number(index);
            if (QFileInfo::exists(from) && !QFile::rename(from, to))
                return fail(QStringLiteral("Could not rotate log file: ") + from);
        }
        if (!QFile::rename(path, path + QStringLiteral(".1")))
            return fail(QStringLiteral("Could not rotate the active log file."));
    }

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append))
        return fail(file.errorString());
    if (file.write(bytes) != bytes.size())
        return fail(file.errorString());
    return true;
}

QString RotatingLog::readLastLines(const QString& path, int maxLines) {
    QFile file(path);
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

} // namespace coredeck
