#pragma once

#include <QSqlDatabase>
#include <QString>

namespace coredeck {

// Creates a transactionally consistent SQLite snapshot without copying a live
// database file (which may still have uncheckpointed WAL pages).
class DatabaseBackupService final {
public:
    static bool createSnapshot(const QSqlDatabase& database,
                               const QString& destination,
                               QString* error = nullptr);
    static bool verifySnapshot(const QString& path, QString* error = nullptr);
    static bool createCompanionFiles(const QString& databaseBackupPath, const QString& dataDirectory,
                                     const QString& settingsFilePath, QString* error = nullptr);
    static bool restoreCompanionFiles(const QString& databaseBackupPath, const QString& dataDirectory,
                                      const QString& settingsFilePath, QString* error = nullptr);
};

} // namespace coredeck
