#include "core/singbox_config_builder.h"
#include "core/singbox_adapter.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QStringList>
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
QStringList csvValues(const QString& value) {
    QStringList values;
    for(const auto& item:value.split(QRegularExpression(QStringLiteral("[,;\\r\\n]+")),Qt::SkipEmptyParts)){
        const QString trimmed=item.trimmed();if(!trimmed.isEmpty())values.append(trimmed);
    }
    return values;
}
bool parseHysteria2PortRanges(const QString& input,QJsonArray* ports,QString* error) {
    if(!ports||!error)return false;
    const QStringList ranges=input.split(QLatin1Char(','),Qt::SkipEmptyParts);
    const QRegularExpression rangeExpression(QStringLiteral("^\\s*(\\d{1,5})\\s*[-:]\\s*(\\d{1,5})\\s*$"));
    const QRegularExpression singleExpression(QStringLiteral("^\\s*(\\d{1,5})\\s*$"));
    for(const QString& raw:ranges){
        const QString value=raw.trimmed();
        auto match=rangeExpression.match(value);
        int first=0,last=0;
        if(match.hasMatch()){
            bool firstOk=false,lastOk=false;
            first=match.captured(1).toInt(&firstOk);last=match.captured(2).toInt(&lastOk);
            if(!firstOk||!lastOk){*error=QStringLiteral("Hysteria2 port ranges must use valid numeric ports.");return false;}
        }else{
            match=singleExpression.match(value);
            if(!match.hasMatch()){*error=QStringLiteral("Hysteria2 port hopping must use ports like 20000-30000 or 20000:30000, separated by commas.");return false;}
            bool ok=false;first=match.captured(1).toInt(&ok);if(!ok){*error=QStringLiteral("Hysteria2 port ranges must use valid numeric ports.");return false;}last=first;
        }
        if(first<1||last>65535||first>last){*error=QStringLiteral("Hysteria2 port ranges must be ordered between 1 and 65535.");return false;}
        ports->append(QStringLiteral("%1:%2").arg(first).arg(last));
    }
    if(ports->isEmpty()){*error=QStringLiteral("Hysteria2 port hopping range is empty.");return false;}
    return true;
}
QJsonArray stringArray(const QStringList& values) {
    QJsonArray array;for(const auto& value:values)array.append(value);return array;
}
QJsonObject wireGuardEndpoint(const Server& server,const QJsonObject& settings,QString* error) {
    const QString privateKey=stringValue(settings,QStringLiteral("privateKey"));
    const QString peerPublicKey=stringValue(settings,QStringLiteral("peerPublicKey"));
    const QStringList addresses=csvValues(stringValue(settings,QStringLiteral("localAddress")));
    const QStringList allowedIps=csvValues(stringValue(settings,QStringLiteral("allowedIPs"),QStringLiteral("0.0.0.0/0, ::/0")));
    const auto decodeKey=[](const QString& key){return QByteArray::fromBase64(key.toLatin1(),QByteArray::AbortOnBase64DecodingErrors);};
    if(decodeKey(privateKey).size()!=32||decodeKey(peerPublicKey).size()!=32){
        *error=QStringLiteral("WireGuard private and peer public keys must be valid Base64-encoded 32-byte keys.");return {};
    }
    if(addresses.isEmpty()||allowedIps.isEmpty()){
        *error=QStringLiteral("WireGuard requires local interface addresses and peer allowed IP ranges.");return {};
    }
    const QString psk=stringValue(settings,QStringLiteral("preSharedKey"));
    if(!psk.isEmpty()&&decodeKey(psk).size()!=32){
        *error=QStringLiteral("WireGuard pre-shared key must be empty or a valid Base64-encoded 32-byte key.");return {};
    }
    bool keepaliveOk=false;const int keepalive=stringValue(settings,QStringLiteral("keepalive"),QStringLiteral("25")).toInt(&keepaliveOk);
    if(!keepaliveOk||keepalive<0||keepalive>65535){*error=QStringLiteral("WireGuard keepalive must be between 0 and 65535 seconds.");return {};}
    bool mtuOk=false;const int mtu=stringValue(settings,QStringLiteral("mtu"),QStringLiteral("1408")).toInt(&mtuOk);
    if(!mtuOk||mtu<576||mtu>9000){*error=QStringLiteral("WireGuard MTU must be between 576 and 9000.");return {};}
    QJsonObject peer{{QStringLiteral("address"),server.address},{QStringLiteral("port"),static_cast<int>(server.port)},
        {QStringLiteral("public_key"),peerPublicKey},{QStringLiteral("allowed_ips"),stringArray(allowedIps)},
        {QStringLiteral("persistent_keepalive_interval"),keepalive}};
    if(!psk.isEmpty())peer.insert(QStringLiteral("pre_shared_key"),psk);
    QJsonObject endpoint{{QStringLiteral("type"),QStringLiteral("wireguard")},{QStringLiteral("tag"),QStringLiteral("wg-endpoint")},
        {QStringLiteral("system"),false},{QStringLiteral("mtu"),mtu},{QStringLiteral("address"),stringArray(addresses)},
        {QStringLiteral("private_key"),privateKey},{QStringLiteral("peers"),QJsonArray{peer}}};
    const QString reserved=stringValue(settings,QStringLiteral("reserved"));
    if(!reserved.isEmpty()){
        const QStringList bytes=csvValues(reserved);
        if(bytes.size()!=3){*error=QStringLiteral("WireGuard reserved must contain exactly three comma-separated bytes.");return {};}
        QJsonArray values;for(const auto& byte:bytes){bool ok=false;const int value=byte.toInt(&ok);if(!ok||value<0||value>255){*error=QStringLiteral("WireGuard reserved values must be between 0 and 255.");return {};}values.append(value);}
        peer.insert(QStringLiteral("reserved"),values);endpoint.insert(QStringLiteral("peers"),QJsonArray{peer});
    }
    return endpoint;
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
        const QString portHoppingRange=stringValue(s,QStringLiteral("portHoppingRange")).trimmed();
        if(!portHoppingRange.isEmpty()){
            QJsonArray serverPorts;
            if(!parseHysteria2PortRanges(portHoppingRange,&serverPorts,error))return {};
            out.remove(QStringLiteral("server_port"));
            out.insert(QStringLiteral("server_ports"),serverPorts);
            const QString hopInterval=stringValue(s,QStringLiteral("hopInterval"),QStringLiteral("30s")).trimmed();
            const QRegularExpression durationExpression(QStringLiteral("^[1-9]\\d*(ms|s|m|h)$"));
            if(!durationExpression.match(hopInterval).hasMatch()){
                *error=QStringLiteral("Hysteria2 hop interval must be a positive duration such as 30s or 1m.");return {};
            }
            out.insert(QStringLiteral("hop_interval"),hopInterval);
        }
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
SingBoxConfigBuildResult SingBoxConfigBuilder::build(const Instance& instance,const Server& server,const QString& apiSecret) const {
    return build(instance,QList<Server>{server},apiSecret);
}
SingBoxConfigBuildResult SingBoxConfigBuilder::build(const Instance& instance,const QList<Server>& chain,const QString& apiSecret) const {
    if(!instance.hasValidIdentity())return {false,{},QStringLiteral("Instance identity is invalid.")};
    if(instance.socksPort==0||instance.socksPort>45535||instance.httpPort==0||instance.socksPort==instance.httpPort)
        return {false,{},QStringLiteral("Instance local SOCKS/HTTP ports are invalid.")};
    if(chain.isEmpty())return {false,{},QStringLiteral("At least one server is required.")};
    const bool isWireGuard=chain.size()==1&&chain.first().protocol.compare(QStringLiteral("wireguard"),Qt::CaseInsensitive)==0;
    QJsonArray endpoints;
    if(isWireGuard){
        const auto& server=chain.first();
        if(server.address.trimmed().isEmpty()||server.port==0)return {false,{},QStringLiteral("WireGuard peer endpoint address and port are required.")};
        QJsonParseError parseError;const auto parsed=QJsonDocument::fromJson(server.settingsJson.toUtf8(),&parseError);
        if(parseError.error!=QJsonParseError::NoError||!parsed.isObject())return {false,{},QStringLiteral("WireGuard settings must be valid JSON.")};
        QString error;const auto endpoint=wireGuardEndpoint(server,parsed.object(),&error);
        if(!error.isEmpty())return {false,{},error};
        endpoints.append(endpoint);
    }
    QJsonArray outbounds;
    for(qsizetype i=0;i<chain.size()&&!isWireGuard;++i){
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
        {QStringLiteral("route"),QJsonObject{{QStringLiteral("final"),isWireGuard?QStringLiteral("wg-endpoint"):QStringLiteral("proxy")},{QStringLiteral("auto_detect_interface"),true}}},
        {QStringLiteral("experimental"),QJsonObject{{QStringLiteral("clash_api"),QJsonObject{
            {QStringLiteral("external_controller"),QStringLiteral("127.0.0.1:%1").arg(static_cast<int>(instance.socksPort)+20000)},
            {QStringLiteral("secret"),apiSecret}
        }}}}
    };
    if(isWireGuard)config.insert(QStringLiteral("endpoints"),endpoints);
    const auto document=QJsonDocument(config);
    const auto validation=SingBoxAdapter().validateConfig(document.toJson(QJsonDocument::Compact));
    if(!validation.valid)return {false,{},validation.error};
    return {true,document,{}};
}
} // namespace coredeck
