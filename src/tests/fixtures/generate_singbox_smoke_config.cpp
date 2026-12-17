#include "core/singbox_config_builder.h"
#include <QCoreApplication>
#include <QFile>
#include <QTextStream>
using namespace coredeck;
int main(int argc,char* argv[]){
    QCoreApplication app(argc,argv);
    if(argc!=2){QTextStream(stderr)<<"Usage: coredeck_singbox_smoke_config <output.json>\n";return 2;}
    Instance instance;instance.name=QStringLiteral("sing-box smoke test");instance.socksPort=18080;instance.httpPort=18081;
    Server entry;entry.name=QStringLiteral("Entry");entry.protocol=QStringLiteral("hysteria2");entry.address=QStringLiteral("entry.example.net");entry.port=443;
    entry.settingsJson=QStringLiteral(R"({"password":"smoke-entry-secret","sni":"entry.example.net"})");
    Server exit;exit.name=QStringLiteral("Exit");exit.protocol=QStringLiteral("anytls");exit.address=QStringLiteral("exit.example.net");exit.port=443;
    exit.settingsJson=QStringLiteral(R"({"password":"smoke-exit-secret","sni":"exit.example.net"})");
    const auto result=SingBoxConfigBuilder().build(instance,QList<Server>{entry,exit},QStringLiteral("smoke-api-secret"));
    if(!result.ok){QTextStream(stderr)<<result.error<<Qt::endl;return 1;}
    QFile file(QString::fromLocal8Bit(argv[1]));
    if(!file.open(QIODevice::WriteOnly|QIODevice::Truncate)){QTextStream(stderr)<<file.errorString()<<Qt::endl;return 1;}
    const auto bytes=result.document.toJson(QJsonDocument::Indented);
    if(file.write(bytes)!=bytes.size()){QTextStream(stderr)<<file.errorString()<<Qt::endl;return 1;}
    return 0;
}
