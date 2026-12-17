#pragma once
#include <QObject>
#include <QTcpSocket>
#include <QTimer>
#include <QElapsedTimer>
namespace coredeck {
class LatencyProbe final:public QObject{
    Q_OBJECT
public:
    explicit LatencyProbe(QObject* parent=nullptr);
    void start(const QString& host,quint16 port,int timeoutMs=5000);
signals:
    void finished(bool success,qint64 elapsedMs,const QString& error);
private:
    void complete(bool success,const QString& error={});
    QTcpSocket socket_;
    QTimer timeout_;
    QElapsedTimer elapsed_;
    bool completed_{false};
};
} // namespace coredeck
