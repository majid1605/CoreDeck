#pragma once
#include "domain/instance.h"
#include <QSqlDatabase>
#include <QString>
#include <optional>
namespace coredeck {
class InstanceRepository final {
public:
    explicit InstanceRepository(const QString& databasePath);
    explicit InstanceRepository(const QSqlDatabase& sharedDatabase);
    ~InstanceRepository();
    InstanceRepository(const InstanceRepository&)=delete;
    InstanceRepository& operator=(const InstanceRepository&)=delete;
    [[nodiscard]] bool isOpen()const noexcept;
    [[nodiscard]] QString lastError()const;
    [[nodiscard]] int schemaVersion() const;
    [[nodiscard]] QList<Instance> all()const;
    [[nodiscard]] std::optional<Instance> find(const QUuid& id)const;
    [[nodiscard]] QString setting(const QString& key)const;
    bool setSetting(const QString& key,const QString& value);
    bool backupTo(const QString& destinationPath);
    bool resetTransientStates();
    bool save(const Instance& instance);
    bool remove(const QUuid& id);
private:
    bool initializeSchema();
    QString connectionName_;
    QSqlDatabase database_;
    bool ownsConnection_{true};
    mutable QString lastError_;
};
} // namespace coredeck
