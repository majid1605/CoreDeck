#pragma once
#include <QString>

namespace coredeck {

class RotatingLog final {
public:
    // Appends one UTF-8 record and keeps at most backupCount rotated files.
    // Rotation occurs before the active file would exceed maxBytes.
    static bool append(const QString& path, const QString& record,
                       qint64 maxBytes = 5 * 1024 * 1024,
                       int backupCount = 3,
                       QString* error = nullptr);

    // Reads the last N lines from a log file.
    static QString readLastLines(const QString& path, int maxLines = 100);
};

} // namespace coredeck
