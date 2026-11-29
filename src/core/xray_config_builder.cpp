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
QJsonObject makeProxyOutbound(const Server& server,const QJsonObject& settings,QString* error,const QString& tag) {
    QJsonObject outbound{{QStringLiteral("tag"),tag}};
    const QString protocol=server.protocol.toLower();
    if(protocol==QStringLiteral("vless")){
        const QString userId=valueString(settings,QStringLiteral("user"));
        if(QUuid::fromString(userId).isNull()){*error=QStringLiteral("VLESS requires a valid user UUID.");return {};}
        const QString security=valueString(settings,QStringLiteral("security"));
        if(security==QStringLiteral("reality")&&(valueString(settings,QStringLiteral("pbk")).isEmpty()||valueString(settings,QStringLiteral("sni")).isEmpty())){*error=QStringLiteral("VLESS Reality requires a public key and server name.");return {};}
        QJsonObject user{{QStringLiteral("id"),userId},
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
        if(QUuid::fromString(id).isNull()){*error=QStringLiteral("VMess requires a valid user UUID.");return {}; }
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
        if(password.isEmpty()){*error=QStringLiteral("Trojan requires a password.");return {};}
        outbound.insert(QStringLiteral("protocol"),QStringLiteral("trojan"));
        outbound.insert(QStringLiteral("settings"),QJsonObject{{QStringLiteral("servers"),QJsonArray{
            QJsonObject{{QStringLiteral("address"),server.address},{QStringLiteral("port"),server.port},
                {QStringLiteral("password"),password}}}}});
        outbound.insert(QStringLiteral("streamSettings"),streamSettings(settings,QStringLiteral("tls")));
    }else if(protocol==QStringLiteral("shadowsocks")){
        if(valueString(settings,QStringLiteral("method")).isEmpty()||valueString(settings,QStringLiteral("password")).isEmpty()){*error=QStringLiteral("Shadowsocks requires a method and password.");return {};}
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
    return build(instance,QList<Server>{server});
}
XrayConfigBuildResult XrayConfigBuilder::build(const Instance& instance,const QList<Server>& chain)const{
    if(!instance.hasValidIdentity())return {false,{},QStringLiteral("Instance identity is invalid.")};
    if(instance.socksPort==0||instance.httpPort==0||instance.socksPort==instance.httpPort||instance.socksPort>45535)
        return {false,{},QStringLiteral("Instance local ports are invalid or leave no room for the Xray API port.")};
    if(chain.isEmpty())return {false,{},QStringLiteral("At least one server is required.")};
    QJsonArray outbounds;
    for(qsizetype i=0;i<chain.size();++i){
        const auto& server=chain.at(i);
        if(server.address.trimmed().isEmpty()||server.port==0)
            return {false,{},QStringLiteral("Chain node %1 has an invalid address or port.").arg(i+1)};
        QJsonParseError parseError;
        const auto settingsDocument=QJsonDocument::fromJson(server.settingsJson.toUtf8(),&parseError);
        if(parseError.error!=QJsonParseError::NoError||!settingsDocument.isObject())
            return {false,{},QStringLiteral("Chain node %1 has invalid settings JSON.").arg(i+1)};
        const QString tag=i==chain.size()-1?QStringLiteral("proxy"):QStringLiteral("chain-%1").arg(i);
        QString error;
        QJsonObject outbound=makeProxyOutbound(server,settingsDocument.object(),&error,tag);
        if(!error.isEmpty())return {false,{},error};
        if(i>0){
            QJsonObject stream=outbound.value(QStringLiteral("streamSettings")).toObject();
            QJsonObject sockopt=stream.value(QStringLiteral("sockopt")).toObject();
            sockopt.insert(QStringLiteral("dialerProxy"),QStringLiteral("chain-%1").arg(i-1));
            stream.insert(QStringLiteral("sockopt"),sockopt);
            outbound.insert(QStringLiteral("streamSettings"),stream);
        }
        outbounds.append(outbound);
    }
    outbounds.append(QJsonObject{{QStringLiteral("tag"),QStringLiteral("direct")},
        {QStringLiteral("protocol"),QStringLiteral("freedom")},{QStringLiteral("settings"),QJsonObject{}}});
    outbounds.append(QJsonObject{{QStringLiteral("tag"),QStringLiteral("block")},
        {QStringLiteral("protocol"),QStringLiteral("blackhole")},{QStringLiteral("settings"),QJsonObject{}}});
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
    QJsonParseError dnsError;const auto dnsDoc=QJsonDocument::fromJson(instance.dnsJson.toUtf8(),&dnsError);
    if(dnsError.error!=QJsonParseError::NoError||!dnsDoc.isObject())return {false,{},QStringLiteral("Instance DNS settings must be a JSON object.")};
    QJsonParseError routingError;const auto customRules=QJsonDocument::fromJson(instance.routingRulesJson.toUtf8(),&routingError);
    if(routingError.error!=QJsonParseError::NoError||!customRules.isArray())return {false,{},QStringLiteral("Instance routing rules must be a JSON array.")};
    QJsonArray routingRules;
    for(const auto& rule:customRules.array()){if(!rule.isObject())return {false,{},QStringLiteral("Every routing rule must be a JSON object.")};routingRules.append(rule);}
    routingRules.append(QJsonObject{{QStringLiteral("type"),QStringLiteral("field")},{QStringLiteral("inboundTag"),QJsonArray{QStringLiteral("socks-in"),QStringLiteral("http-in")}},{QStringLiteral("outboundTag"),QStringLiteral("proxy")}});
    const quint16 apiPort=static_cast<quint16>(instance.socksPort+20000);
    const QJsonObject api{{QStringLiteral("tag"),QStringLiteral("api")},
        {QStringLiteral("listen"),QStringLiteral("127.0.0.1:")+QString::number(apiPort)},
        {QStringLiteral("services"),QJsonArray{QStringLiteral("StatsService")}}};
    const QJsonObject policy{{QStringLiteral("system"),QJsonObject{
        {QStringLiteral("statsInboundUplink"),true},{QStringLiteral("statsInboundDownlink"),true},
        {QStringLiteral("statsOutboundUplink"),true},{QStringLiteral("statsOutboundDownlink"),true}
    }}};
    QJsonObject config{
        {QStringLiteral("dns"),dnsDoc.object()},
        {QStringLiteral("log"),QJsonObject{{QStringLiteral("loglevel"),QStringLiteral("warning")}}},
        {QStringLiteral("api"),api},
        {QStringLiteral("stats"),QJsonObject{}},
        {QStringLiteral("policy"),policy},
        {QStringLiteral("inbounds"),QJsonArray{socksInbound,httpInbound}},
        {QStringLiteral("outbounds"),outbounds},
        {QStringLiteral("routing"),QJsonObject{{QStringLiteral("domainStrategy"),QStringLiteral("AsIs")},{QStringLiteral("rules"),routingRules}}}
    };
    const auto validation=XrayAdapter().validateConfig(QJsonDocument(config).toJson(QJsonDocument::Compact));
    if(!validation.valid)return {false,{},validation.error};
    return {true,QJsonDocument(config),{}};
}
} // namespace coredeck
