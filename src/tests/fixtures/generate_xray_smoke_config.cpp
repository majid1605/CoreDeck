#include "core/xray_config_builder.h"
#include <QCoreApplication>
#include <QFile>
#include <QTextStream>
using namespace coredeck;
int main(int argc,char* argv[]){
    QCoreApplication app(argc,argv);
    if(argc!=2){QTextStream(stderr)<<"Usage: coredeck_xray_smoke_config <output.json>\n";return 2;}
    Instance instance;instance.name=QStringLiteral("Xray smoke test");instance.socksPort=18080;instance.httpPort=18081;
    Server entry;entry.name=QStringLiteral("Entry");entry.protocol=QStringLiteral("vless");entry.address=QStringLiteral("entry.example.net");entry.port=443;
    entry.settingsJson=QStringLiteral(R"({"user":"11111111-1111-4111-8111-111111111111","security":"tls","sni":"entry.example.net","network":"tcp"})");
    Server exit;exit.name=QStringLiteral("Exit");exit.protocol=QStringLiteral("trojan");exit.address=QStringLiteral("exit.example.net");exit.port=443;
    exit.settingsJson=QStringLiteral(R"({"user":"smoke-test-password","security":"tls","sni":"exit.example.net","network":"tcp"})");
    const auto result=XrayConfigBuilder().build(instance,QList<Server>{entry,exit});
    if(!result.ok){QTextStream(stderr)<<result.error<<Qt::endl;return 1;}
    QFile file(QString::fromLocal8Bit(argv[1]));
    if(!file.open(QIODevice::WriteOnly|QIODevice::Truncate)){QTextStream(stderr)<<file.errorString()<<Qt::endl;return 1;}
    const auto bytes=result.document.toJson(QJsonDocument::Indented);
    if(file.write(bytes)!=bytes.size()){QTextStream(stderr)<<file.errorString()<<Qt::endl;return 1;}
    return 0;
}
