#include "core/singbox_config_builder.h"
#include "core/singbox_adapter.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonParseError>
namespace coredeck {
namespace {
QString stringValue(const QJsonObject& o,const QString& k,const QString& fallback={}) {
    const auto v=o.value(k); return v.isString()?v.toString():fallback;
}
QJsonObject tlsSettings(const QJsonObject& s,const QString& host) {
    QJsonObject tls{{QStringLiteral("enabled"),true}};
    const QString sni=stringValue(s,QStringLiteral("sni"),host);
    if(!sni.isEmpty()) tls.insert(QStringLiteral("server_name"),sni);
    tls.insert(QStringLiteral("insecure"),s.value(QStringLiteral("allowInsecure")).toBool(false));
    const QString fp=stringValue(s,QStringLiteral("fp"));
    if(!fp.isEmpty()) tls.insert(QStringLiteral("utls"),QJsonObject{{QStringLiteral("enabled"),true},{QStringLiteral("fingerprint"),fp}});
    const QString alpn=stringValue(s,QStringLiteral("alpn"));
    if(!alpn.isEmpty()) tls.insert(QStringLiteral("alpn"),QJsonArray{alpn});
    return tls;
}
QJsonObject proxyOutbound(const Server& server,const QJsonObject& s,QString* error,const QString& tag) {
    const QString protocol=server.protocol.toLower();
    QJsonObject out{{QStringLiteral("tag"),tag},
                    {QStringLiteral("server"),server.address},
                    {QStringLiteral("server_port"),static_cast<int>(server.port)}};
    if(protocol==QStringLiteral("hysteria2")) {
        const QString password=stringValue(s,QStringLiteral("password"));
        if(password.isEmpty()){*error=QStringLiteral("Hysteria2 requires a password/authentication token.");return {};}
        out.insert(QStringLiteral("type"),QStringLiteral("hysteria2"));
        out.insert(QStringLiteral("password"),password);
        out.insert(QStringLiteral("tls"),tlsSettings(s,server.address));
        const QString obfsType=stringValue(s,QStringLiteral("obfsType"));
        if(!obfsType.isEmpty()) out.insert(QStringLiteral("obfs"),QJsonObject{{QStringLiteral("type"),obfsType},{QStringLiteral("password"),stringValue(s,QStringLiteral("obfsPassword"))}});
        bool ok=false;const int up=stringValue(s,QStringLiteral("upMbps")).toInt(&ok);if(ok&&up>0)out.insert(QStringLiteral("up_mbps"),up);
        const int down=stringValue(s,QStringLiteral("downMbps")).toInt(&ok);if(ok&&down>0)out.insert(QStringLiteral("down_mbps"),down);
    } else if(protocol==QStringLiteral("tuic")) {
        const QString uuid=stringValue(s,QStringLiteral("uuid"));
        const QString password=stringValue(s,QStringLiteral("password"));
        if(QUuid::fromString(uuid).isNull()||password.isEmpty()){*error=QStringLiteral("TUIC requires a valid UUID and password.");return {};}
        out.insert(QStringLiteral("type"),QStringLiteral("tuic"));
        out.insert(QStringLiteral("uuid"),uuid);out.insert(QStringLiteral("password"),password);
        out.insert(QStringLiteral("tls"),tlsSettings(s,server.address));
        out.insert(QStringLiteral("congestion_control"),stringValue(s,QStringLiteral("congestionControl"),QStringLiteral("bbr")));
        out.insert(QStringLiteral("udp_relay_mode"),stringValue(s,QStringLiteral("udpRelayMode"),QStringLiteral("native")));
        out.insert(QStringLiteral("zero_rtt_handshake"),s.value(QStringLiteral("zeroRtt")).toBool(false));
    } else if(protocol==QStringLiteral("anytls")) {
        const QString password=stringValue(s,QStringLiteral("password"));
        if(password.isEmpty()){*error=QStringLiteral("AnyTLS requires a password.");return {};}
        out.insert(QStringLiteral("type"),QStringLiteral("anytls"));out.insert(QStringLiteral("password"),password);
        out.insert(QStringLiteral("tls"),tlsSettings(s,server.address));
        out.insert(QStringLiteral("idle_session_check_interval"),stringValue(s,QStringLiteral("idleCheck"),QStringLiteral("30s")));
        out.insert(QStringLiteral("idle_session_timeout"),stringValue(s,QStringLiteral("idleTimeout"),QStringLiteral("30s")));
        bool ok=false;const int minIdle=stringValue(s,QStringLiteral("minIdle")).toInt(&ok);if(ok&&minIdle>=0)out.insert(QStringLiteral("min_idle_session"),minIdle);
    } else if(protocol==QStringLiteral("naive")) {
        const QString username=stringValue(s,QStringLiteral("username"));
        const QString password=stringValue(s,QStringLiteral("password"));
        if(username.isEmpty()||password.isEmpty()){*error=QStringLiteral("NaiveProxy requires a username and password.");return {};}
        out.insert(QStringLiteral("type"),QStringLiteral("naive"));out.insert(QStringLiteral("username"),username);out.insert(QStringLiteral("password"),password);
        out.insert(QStringLiteral("tls"),tlsSettings(s,server.address));
        out.insert(QStringLiteral("quic"),s.value(QStringLiteral("quic")).toBool(false));
        const QString headers=stringValue(s,QStringLiteral("extraHeaders"));
        if(!headers.isEmpty()) {
            QJsonObject extra;
            const auto lines=headers.split(QLatin1Char('\n'),Qt::SkipEmptyParts);
            for(const auto& line:lines){const int sep=line.indexOf(QLatin1Char(':'));if(sep>0)extra.insert(line.left(sep).trimmed(),line.mid(sep+1).trimmed());}
            if(!extra.isEmpty())out.insert(QStringLiteral("extra_headers"),extra);
        }
    } else if(protocol==QStringLiteral("wireguard")) {
        *error=QStringLiteral("WireGuard uses sing-box's Endpoint API (not a normal outbound). Endpoint routing support is being added separately; this profile is saved but cannot be started yet.");
        return {};
    } else {
        *error=QStringLiteral("Protocol '%1' is not yet available through the sing-box adapter.").arg(protocol);
        return {};
    }
    return out;
}
}
SingBoxConfigBuildResult SingBoxConfigBuilder::build(const Instance& instance,const Server& server) const {
    return build(instance,QList<Server>{server});
}
SingBoxConfigBuildResult SingBoxConfigBuilder::build(const Instance& instance,const QList<Server>& chain) const {
    if(!instance.hasValidIdentity())return {false,{},QStringLiteral("Instance identity is invalid.")};
    if(instance.socksPort==0||instance.httpPort==0||instance.socksPort==instance.httpPort)
        return {false,{},QStringLiteral("Instance local SOCKS/HTTP ports are invalid.")};
    if(chain.isEmpty())return {false,{},QStringLiteral("At least one server is required.")};
    QJsonArray outbounds;
    for(qsizetype i=0;i<chain.size();++i){
        const auto& server=chain.at(i);
        if(server.address.trimmed().isEmpty()||server.port==0)
            return {false,{},QStringLiteral("Chain node %1 has an invalid address or port.").arg(i+1)};
        QJsonParseError parseError;const auto parsed=QJsonDocument::fromJson(server.settingsJson.toUtf8(),&parseError);
        if(parseError.error!=QJsonParseError::NoError||!parsed.isObject())
            return {false,{},QStringLiteral("Chain node %1 has invalid settings JSON.").arg(i+1)};
        const QString tag=i==chain.size()-1?QStringLiteral("proxy"):QStringLiteral("chain-%1").arg(i);
        QString error;QJsonObject outbound=proxyOutbound(server,parsed.object(),&error,tag);
        if(!error.isEmpty())return {false,{},QStringLiteral("Chain node %1: %2").arg(i+1).arg(error)};
        // The current node is the exit hop; it dials through the previous entry hop.
        if(i>0)outbound.insert(QStringLiteral("detour"),QStringLiteral("chain-%1").arg(i-1));
        outbounds.append(outbound);
    }
    QJsonArray inbounds{
        QJsonObject{{QStringLiteral("type"),QStringLiteral("socks")},{QStringLiteral("tag"),QStringLiteral("socks-in")},{QStringLiteral("listen"),QStringLiteral("127.0.0.1")},{QStringLiteral("listen_port"),instance.socksPort}},
        QJsonObject{{QStringLiteral("type"),QStringLiteral("http")},{QStringLiteral("tag"),QStringLiteral("http-in")},{QStringLiteral("listen"),QStringLiteral("127.0.0.1")},{QStringLiteral("listen_port"),instance.httpPort}}
    };
    outbounds.append(QJsonObject{{QStringLiteral("type"),QStringLiteral("direct")},{QStringLiteral("tag"),QStringLiteral("direct")}});
    QJsonObject config{
        {QStringLiteral("log"),QJsonObject{{QStringLiteral("level"),QStringLiteral("warn")}}},
        {QStringLiteral("inbounds"),inbounds},
        {QStringLiteral("outbounds"),outbounds},
        {QStringLiteral("route"),QJsonObject{{QStringLiteral("final"),QStringLiteral("proxy")},{QStringLiteral("auto_detect_interface"),true}}}
    };
    const auto document=QJsonDocument(config);
    const auto validation=SingBoxAdapter().validateConfig(document.toJson(QJsonDocument::Compact));
    if(!validation.valid)return {false,{},validation.error};
    return {true,document,{}};
}
} // namespace coredeck
