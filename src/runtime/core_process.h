#pragma once
#include "domain/instance.h"
#include <QObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStringList>
namespace coredeck {
class CoreProcess final : public QObject {
    Q_OBJECT
public:
    explicit CoreProcess(QUuid instanceId, QObject* parent = nullptr);
    ~CoreProcess() override;
    [[nodiscard]] QUuid instanceId() const noexcept;
    [[nodiscard]] InstanceState state() const noexcept;
    [[nodiscard]] bool isRunning() const noexcept;
    [[nodiscard]] qint64 processId() const noexcept;
    bool start(const QString& program, const QStringList& arguments, const QString& workingDirectory = {});
    [[nodiscard]] static QProcessEnvironment buildProcessEnvironment(const QString& program);
    void stop(int gracefulTimeoutMs = 3000);
signals:
    void stateChanged(coredeck::InstanceState state);
    void logMessage(const QString& message);
    void processError(const QString& message);
    void finished(int exitCode, QProcess::ExitStatus exitStatus);
private:
    void setState(InstanceState state);
    void readOutput();
    QUuid instanceId_;
    QProcess process_;
    InstanceState state_{InstanceState::Stopped};
    bool stopRequested_{false};
};
} // namespace coredeck
