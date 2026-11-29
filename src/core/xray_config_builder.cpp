#include "core/xray_config_builder.h"
#include "core/xray_adapter.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonParseError>

namespace coredeck {
namespace {
QString valueString(const QJsonObject& object,const QString& key,const QString& fallback={}) {
    const auto value=object.value(key);
    if(value.isString())return value.toString();
    if(value.isDouble())return QString::number(value.toInt());
    return fallback;
}
QJsonObject streamSettings(const QJsonObject& settings,const QString& defaultSecurity={}) {
    const QString network=valueString(settings,QStringLiteral("net"),valueString(settings,QStringLiteral("type"),QStringLiteral("tcp")));
    const QString security=valueString(settings,QStringLiteral("security"),valueString(settings,QStringLiteral("tls"),defaultSecurity));
    QJsonObject stream{{QStringLiteral("network"),network},{QStringLiteral("security"),security}};
    if(security==QStringLiteral("tls")){
        QJsonObject tls;
        const QString sni=valueString(settings,QStringLiteral("sni"),valueString(settings,QStringLiteral("host")));
        if(!sni.isEmpty())tls.insert(QStringLiteral("serverName"),sni);
        tls.insert(QStringLiteral("allowInsecure"),settings.value(QStringLiteral("allowInsecure")).toBool(false));
        stream.insert(QStringLiteral("tlsSettings"),tls);
    }else if(security==QStringLiteral("reality")){
        QJsonObject reality;
        const QString sni=valueString(settings,QStringLiteral("sni"));
        if(!sni.isEmpty())reality.insert(QStringLiteral("serverName"),sni);
        reality.insert(QStringLiteral("fingerprint"),valueString(settings,QStringLiteral("fp"),QStringLiteral("chrome")));
        reality.insert(QStringLiteral("publicKey"),valueString(settings,QStringLiteral("pbk")));
        reality.insert(QStringLiteral("shortId"),valueString(settings,QStringLiteral("sid")));
        reality.insert(QStringLiteral("spiderX"),valueString(settings,QStringLiteral("spx")));
        stream.insert(QStringLiteral("realitySettings"),reality);
    }
    if(network==QStringLiteral("ws")){
        QJsonObject ws;
        const QString path=valueString(settings,QStringLiteral("path"));
        if(!path.isEmpty())ws.insert(QStringLiteral("path"),path);
        const QString host=valueString(settings,QStringLiteral("host"));
        if(!host.isEmpty())ws.insert(QStringLiteral("headers"),QJsonObject{{QStringLiteral("Host"),host}});
        stream.insert(QStringLiteral("wsSettings"),ws);
    }else if(network==QStringLiteral("grpc")){
        stream.insert(QStringLiteral("grpcSettings"),QJsonObject{{QStringLiteral("serviceName"),valueString(settings,QStringLiteral("serviceName"))}});
    }
    return stream;
}
QJsonObject makeProxyOutbound(const Server& server,const QJsonObject& settings,QString* error) {
    QJsonObject outbound{{QStringLiteral("tag"),QStringLiteral("proxy")}};
    const QString protocol=server.protocol.toLower();
    if(protocol==QStringLiteral("vless")){
        QJsonObject user{{QStringLiteral("id"),valueString(settings,QStringLiteral("user"))},
                         {QStringLiteral("encryption"),QStringLiteral("none")}};
        const QString flow=valueString(settings,QStringLiteral("flow"));
        if(!flow.isEmpty())user.insert(QStringLiteral("flow"),flow);
        outbound.insert(QStringLiteral("protocol"),QStringLiteral("vless"));
        outbound.insert(QStringLiteral("settings"),QJsonObject{{QStringLiteral("vnext"),QJsonArray{
            QJsonObject{{QStringLiteral("address"),server.address},{QStringLiteral("port"),server.port},
                {QStringLiteral("users"),QJsonArray{user}}}}}});
        outbound.insert(QStringLiteral("streamSettings"),streamSettings(settings));
    }else if(protocol==QStringLiteral("vmess")){
        const QString id=valueString(settings,QStringLiteral("id"));
        const QString alterId=valueString(settings,QStringLiteral("aid"),QStringLiteral("0"));
        bool ok=false;const int aid=alterId.toInt(&ok);
        QJsonObject user{{QStringLiteral("id"),id},{QStringLiteral("alterId"),ok?aid:0},
                         {QStringLiteral("security"),valueString(settings,QStringLiteral("scy"),QStringLiteral("auto"))}};
        outbound.insert(QStringLiteral("protocol"),QStringLiteral("vmess"));
        outbound.insert(QStringLiteral("settings"),QJsonObject{{QStringLiteral("vnext"),QJsonArray{
            QJsonObject{{QStringLiteral("address"),server.address},{QStringLiteral("port"),server.port},
                {QStringLiteral("users"),QJsonArray{user}}}}}});
        outbound.insert(QStringLiteral("streamSettings"),streamSettings(settings));
    }else if(protocol==QStringLiteral("trojan")){
        const QString password=valueString(settings,QStringLiteral("password"),valueString(settings,QStringLiteral("user")));
        outbound.insert(QStringLiteral("protocol"),QStringLiteral("trojan"));
        outbound.insert(QStringLiteral("settings"),QJsonObject{{QStringLiteral("servers"),QJsonArray{
            QJsonObject{{QStringLiteral("address"),server.address},{QStringLiteral("port"),server.port},
                {QStringLiteral("password"),password}}}}});
        outbound.insert(QStringLiteral("streamSettings"),streamSettings(settings,QStringLiteral("tls")));
    }else if(protocol==QStringLiteral("shadowsocks")){
        outbound.insert(QStringLiteral("protocol"),QStringLiteral("shadowsocks"));
        outbound.insert(QStringLiteral("settings"),QJsonObject{{QStringLiteral("servers"),QJsonArray{
            QJsonObject{{QStringLiteral("address"),server.address},{QStringLiteral("port"),server.port},
                {QStringLiteral("method"),valueString(settings,QStringLiteral("method"))},
                {QStringLiteral("password"),valueString(settings,QStringLiteral("password"))}}}}});
    }else if(protocol==QStringLiteral("socks")||protocol==QStringLiteral("http")){
        QJsonObject endpoint{{QStringLiteral("address"),server.address},{QStringLiteral("port"),server.port}};
        const QString user=valueString(settings,QStringLiteral("user"));
        const QString password=valueString(settings,QStringLiteral("password"));
        if(!user.isEmpty())endpoint.insert(QStringLiteral("users"),QJsonArray{QJsonObject{{QStringLiteral("user"),user},{QStringLiteral("pass"),password}}});
        outbound.insert(QStringLiteral("protocol"),protocol);
        outbound.insert(QStringLiteral("settings"),QJsonObject{{QStringLiteral("servers"),QJsonArray{endpoint}}});
    }else{
        *error=QStringLiteral("Unsupported server protocol: %1").arg(protocol);
        return {};
    }
    return outbound;
}
}
XrayConfigBuildResult XrayConfigBuilder::build(const Instance& instance,const Server& server)const{
    if(!instance.hasValidIdentity())return {false,{},QStringLiteral("Instance identity is invalid.")};
    if(instance.socksPort==0||instance.httpPort==0||instance.socksPort==instance.httpPort)
        return {false,{},QStringLiteral("Instance local ports are invalid.")};
    if(server.address.trimmed().isEmpty()||server.port==0)
        return {false,{},QStringLiteral("Server address or port is invalid.")};
    QJsonParseError parseError;
    const auto settingsDocument=QJsonDocument::fromJson(server.settingsJson.toUtf8(),&parseError);
    if(parseError.error!=QJsonParseError::NoError||!settingsDocument.isObject())
        return {false,{},QStringLiteral("Server settings must be a valid JSON object.")};
    QString outboundError;
    const QJsonObject proxy=makeProxyOutbound(server,settingsDocument.object(),&outboundError);
    if(!outboundError.isEmpty())return {false,{},outboundError};
    const QJsonObject socksInbound{
        {QStringLiteral("tag"),QStringLiteral("socks-in")},
        {QStringLiteral("listen"),QStringLiteral("127.0.0.1")},
        {QStringLiteral("port"),instance.socksPort},
        {QStringLiteral("protocol"),QStringLiteral("socks")},
        {QStringLiteral("settings"),QJsonObject{{QStringLiteral("auth"),QStringLiteral("noauth")},{QStringLiteral("udp"),true}}},
        {QStringLiteral("sniffing"),QJsonObject{{QStringLiteral("enabled"),true},{QStringLiteral("destOverride"),QJsonArray{QStringLiteral("http"),QStringLiteral("tls"),QStringLiteral("quic")}}}}
    };
    const QJsonObject httpInbound{
        {QStringLiteral("tag"),QStringLiteral("http-in")},
        {QStringLiteral("listen"),QStringLiteral("127.0.0.1")},
        {QStringLiteral("port"),instance.httpPort},
        {QStringLiteral("protocol"),QStringLiteral("http")},
        {QStringLiteral("settings"),QJsonObject{}}
    };
    const QJsonArray outbounds{proxy,
        QJsonObject{{QStringLiteral("tag"),QStringLiteral("direct")},{QStringLiteral("protocol"),QStringLiteral("freedom")},{QStringLiteral("settings"),QJsonObject{}}},
        QJsonObject{{QStringLiteral("tag"),QStringLiteral("block")},{QStringLiteral("protocol"),QStringLiteral("blackhole")},{QStringLiteral("settings"),QJsonObject{}}}
    };
    QJsonObject config{
        {QStringLiteral("log"),QJsonObject{{QStringLiteral("loglevel"),QStringLiteral("warning")}}},
        {QStringLiteral("inbounds"),QJsonArray{socksInbound,httpInbound}},
        {QStringLiteral("outbounds"),outbounds},
        {QStringLiteral("routing"),QJsonObject{{QStringLiteral("domainStrategy"),QStringLiteral("AsIs")}}}
    };
    const QByteArray json=QJsonDocument(config).toJson(QJsonDocument::Compact);
    const auto validation=XrayAdapter().validateConfig(json);
    if(!validation.valid)return {false,{},validation.error};
    return {true,QJsonDocument(config),{}};
}
} // namespace coredeck
