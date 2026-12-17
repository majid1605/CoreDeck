#include "runtime/latency_probe.h"
namespace coredeck {
LatencyProbe::LatencyProbe(QObject* parent):QObject(parent){
    timeout_.setSingleShot(true);
    connect(&socket_,&QTcpSocket::connected,this,[this]{complete(true,{});});
    connect(&socket_,&QTcpSocket::errorOccurred,this,[this](QAbstractSocket::SocketError){if(!completed_)complete(false,socket_.errorString());});
    connect(&timeout_,&QTimer::timeout,this,[this]{socket_.abort();complete(false,QStringLiteral("Connection timed out."));});
}
void LatencyProbe::start(const QString& host,quint16 port,int timeoutMs){
    if(host.trimmed().isEmpty()||port==0){complete(false,QStringLiteral("Host and port are required."));return;}
    completed_=false;socket_.abort();elapsed_.restart();timeout_.start(qMax(1,timeoutMs));socket_.connectToHost(host,port);
}
void LatencyProbe::complete(bool success,const QString& error){
    if(completed_)return;completed_=true;timeout_.stop();const qint64 elapsed=elapsed_.isValid()?elapsed_.elapsed():-1;
    if(!success)socket_.abort();else socket_.disconnectFromHost();
    emit finished(success,elapsed,error);
}
} // namespace coredeck
