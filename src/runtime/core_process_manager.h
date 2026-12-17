#pragma once
#include "runtime/core_process.h"
#include <QHash>
#include <QObject>

namespace coredeck {
class CoreProcessManager final : public QObject {
    Q_OBJECT
public:
    explicit CoreProcessManager(QObject* parent = nullptr);
    ~CoreProcessManager() override;
    CoreProcess* start(const QUuid& instanceId,const QString& program,
                       const QStringList& arguments,const QString& workingDirectory = {});
    bool stop(const QUuid& instanceId,int gracefulTimeoutMs = 3000);
    bool remove(const QUuid& instanceId);
    void stopAll(int gracefulTimeoutMs = 3000);
    [[nodiscard]] CoreProcess* find(const QUuid& instanceId) const;
    [[nodiscard]] qsizetype count() const noexcept;
private:
    QHash<QUuid,CoreProcess*> processes_;
};
} // namespace coredeck
