#pragma once
#include <QSqlDatabase>
#include <QString>
namespace coredeck {
class DatabaseConnection final {
public:
 explicit DatabaseConnection(const QString& databasePath);
 ~DatabaseConnection();
 DatabaseConnection(const DatabaseConnection&) = delete;
 DatabaseConnection& operator=(const DatabaseConnection&) = delete;
 [[nodiscard]] bool isOpen() const noexcept;
 [[nodiscard]] QString lastError() const;
 [[nodiscard]] QSqlDatabase database() const;
private:
 QString connectionName_;
 QSqlDatabase database_;
 QString lastError_;
};
} // namespace coredeck
