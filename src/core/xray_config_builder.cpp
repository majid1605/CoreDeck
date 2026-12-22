#include "core/xray_config_builder.h"
#include "domain/dns_policy.h"
#include "core/xray_adapter.h"
#include "core/listen_policy.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRegularExpression>

namespace coredeck {
namespace {
QString valueString(const QJsonObject& object,const QString& key,const QString& fallback={}) {
    const auto value=object.value(key);
    if(value.isString())return value.toString();
    if(value.isDouble())return QString::number(value.toInt());
    return fallback;
}
QJsonObject streamSettings(const QJsonObject& settings,const QString& defaultSecurity={}) {
    const QString network = valueString(settings, QStringLiteral("net"),
        valueString(settings, QStringLiteral("type"),
            valueString(settings, QStringLiteral("transport"), QStringLiteral("tcp"))));
    const QString security = valueString(settings, QStringLiteral("securityType"),
        valueString(settings, QStringLiteral("tls"),
            valueString(settings, QStringLiteral("security"), defaultSecurity)));
    QJsonObject stream{{QStringLiteral("network"), network}, {QStringLiteral("security"), security}};

    if (security == QStringLiteral("tls")) {
        QJsonObject tls;
        const QString sni = valueString(settings, QStringLiteral("sni"),
            valueString(settings, QStringLiteral("serverName"), valueString(settings, QStringLiteral("host"))));
        if (!sni.isEmpty()) tls.insert(QStringLiteral("serverName"), sni);
        const QString alpn = valueString(settings, QStringLiteral("alpn"));
        if (!alpn.isEmpty()) {
            QJsonArray protocols;
            for (const QString& item : alpn.split(QLatin1Char(','), Qt::SkipEmptyParts))
                protocols.append(item.trimmed());
            tls.insert(QStringLiteral("alpn"), protocols);
        }
        // Fingerprint for TLS (utls)
        const QString fp = valueString(settings, QStringLiteral("fp"));
        if (!fp.isEmpty()) {
            tls.insert(QStringLiteral("fingerprint"), fp);
        }
        // allowInsecure is intentionally NOT included for Xray 25+ compatibility
        // (Xray 25+ refuses to start when allowInsecure is present)
        stream.insert(QStringLiteral("tlsSettings"), tls);
    } else if (security == QStringLiteral("reality")) {
        QJsonObject reality;
        const QString sni = valueString(settings, QStringLiteral("sni"));
        if (!sni.isEmpty()) reality.insert(QStringLiteral("serverName"), sni);
        reality.insert(QStringLiteral("fingerprint"), valueString(settings, QStringLiteral("fp"), QStringLiteral("chrome")));
        reality.insert(QStringLiteral("publicKey"), valueString(settings, QStringLiteral("pbk"), valueString(settings, QStringLiteral("publicKey"))));
        reality.insert(QStringLiteral("shortId"), valueString(settings, QStringLiteral("sid"), valueString(settings, QStringLiteral("shortId"))));
        reality.insert(QStringLiteral("spiderX"), valueString(settings, QStringLiteral("spx"), valueString(settings, QStringLiteral("spiderX"), QStringLiteral("/"))));
        stream.insert(QStringLiteral("realitySettings"), reality);
    }

    if (network == QStringLiteral("ws")) {
        QJsonObject ws;
        const QString path = valueString(settings, QStringLiteral("path"), valueString(settings, QStringLiteral("wsPath")));
        if (!path.isEmpty()) ws.insert(QStringLiteral("path"), path);
        const QString host = valueString(settings, QStringLiteral("host"), valueString(settings, QStringLiteral("wsHost")));
        QJsonObject headers;
        const QJsonDocument headerDoc = QJsonDocument::fromJson(valueString(settings, QStringLiteral("wsHeaders"), QStringLiteral("{}")).toUtf8());
        if (headerDoc.isObject()) headers = headerDoc.object();
        if (!host.isEmpty()) headers.insert(QStringLiteral("Host"), host);
        if (!headers.isEmpty()) ws.insert(QStringLiteral("headers"), headers);
        stream.insert(QStringLiteral("wsSettings"), ws);
    } else if (network == QStringLiteral("grpc")) {
        stream.insert(QStringLiteral("grpcSettings"), QJsonObject{
            {QStringLiteral("serviceName"), valueString(settings, QStringLiteral("serviceName"), valueString(settings, QStringLiteral("grpcService")))}
        });
    } else if (network == QStringLiteral("xhttp")) {
        stream.insert(QStringLiteral("xhttpSettings"), QJsonObject{
            {QStringLiteral("path"), valueString(settings, QStringLiteral("path"), valueString(settings, QStringLiteral("xhttpPath"), QStringLiteral("/")))},
            {QStringLiteral("mode"), valueString(settings, QStringLiteral("xhttpMode"), QStringLiteral("auto"))},
            {QStringLiteral("host"), valueString(settings, QStringLiteral("host"), valueString(settings, QStringLiteral("sni")))}
        });
    } else if (network == QStringLiteral("httpupgrade")) {
        stream.insert(QStringLiteral("httpupgradeSettings"), QJsonObject{
            {QStringLiteral("path"), valueString(settings, QStringLiteral("path"), valueString(settings, QStringLiteral("h2Path"), QStringLiteral("/")))},
            {QStringLiteral("host"), valueString(settings, QStringLiteral("host"), valueString(settings, QStringLiteral("h2Host")))}
        });
    }
    return stream;
}
bool parseFragmentRanges(const QString& input, QJsonArray* values, int minimum, int maximum, QString* error, const QString& field) {
    if (!values || !error) return false;
    const QStringList parts = input.split(QLatin1Char(','), Qt::SkipEmptyParts);
    if (parts.isEmpty()) { *error = QStringLiteral("Fragment %1 cannot be empty.").arg(field); return false; }
    const QRegularExpression expression(QStringLiteral("^(\\d+)(?:-(\\d+))?$"));
    for (const QString& raw : parts) {
        const QString part = raw.trimmed();
        const auto match = expression.match(part);
        if (!match.hasMatch()) { *error = QStringLiteral("Fragment %1 must contain comma-separated numbers or ranges.").arg(field); return false; }
        bool firstOk = false, lastOk = true;
        const int first = match.captured(1).toInt(&firstOk);
        const int last = match.captured(2).isEmpty() ? first : match.captured(2).toInt(&lastOk);
        if (!firstOk || !lastOk || first < minimum || last > maximum || first > last) {
            *error = QStringLiteral("Fragment %1 values must be ordered between %2 and %3.").arg(field).arg(minimum).arg(maximum);
            return false;
        }
        values->append(part);
    }
    return true;
}
bool addXrayFragment(QJsonArray* outbounds, const QJsonObject& options, QString* error) {
    if (!options.value(QStringLiteral("fragmentEnabled")).toBool(false)) return true;
    const QString packets = options.value(QStringLiteral("fragmentPackets")).toString(QStringLiteral("tlshello")).trimmed();
    if (packets != QStringLiteral("tlshello") && packets != QStringLiteral("1-3")) {
        *error = QStringLiteral("Xray Fragment packets must be tlshello or 1-3.");
        return false;
    }
    QJsonArray lengths, delays;
    if (!parseFragmentRanges(options.value(QStringLiteral("fragmentLengths")).toString(QStringLiteral("3-5,6-8,10-20")),
                             &lengths, 1, 65535, error, QStringLiteral("lengths")) ||
        !parseFragmentRanges(options.value(QStringLiteral("fragmentDelays")).toString(QStringLiteral("10-20")),
                             &delays, 0, 60000, error, QStringLiteral("delays"))) return false;
    const QString maxSplit = options.value(QStringLiteral("fragmentMaxSplit")).toString(QStringLiteral("3-6")).trimmed();
    QJsonArray maxSplitValue;
    if (!parseFragmentRanges(maxSplit, &maxSplitValue, 0, 128, error, QStringLiteral("max split")))
        return false;
    if (maxSplitValue.size() != 1) {
        *error = QStringLiteral("Fragment max split must be a single number or range.");
        return false;
    }
    const QJsonObject settings{
        {QStringLiteral("packets"), packets},
        {QStringLiteral("lengths"), lengths},
        {QStringLiteral("delays"), delays},
        {QStringLiteral("maxSplit"), maxSplit}
    };
    for (qsizetype i = 0; i < outbounds->size(); ++i) {
        QJsonObject outbound = outbounds->at(i).toObject();
        QJsonObject stream = outbound.value(QStringLiteral("streamSettings")).toObject();
        QJsonObject finalmask = stream.value(QStringLiteral("finalmask")).toObject();
        const QJsonArray existingTcp = finalmask.value(QStringLiteral("tcp")).toArray();
        QJsonArray tcp;
        bool fragmentReplaced = false;
        for (const QJsonValue& item : existingTcp) {
            const QJsonObject mask = item.toObject();
            if (mask.value(QStringLiteral("type")).toString() == QStringLiteral("fragment")) {
                if (!fragmentReplaced) {
                    tcp.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("fragment")},
                                           {QStringLiteral("settings"), settings}});
                    fragmentReplaced = true;
                }
            } else {
                tcp.append(item);
            }
        }
        if (!fragmentReplaced)
            tcp.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("fragment")},
                                   {QStringLiteral("settings"), settings}});
        finalmask.insert(QStringLiteral("tcp"), tcp);
        stream.insert(QStringLiteral("finalmask"), finalmask);
        outbound.insert(QStringLiteral("streamSettings"), stream);
        outbounds->replace(i, outbound);
    }
    return true;
}
QJsonObject makeProxyOutbound(const Server& server,const QJsonObject& settings,QString* error,const QString& tag) {
    // Imported Xray outbounds keep their native JSON shape. Do not flatten and
    // rebuild them: credentials, REALITY/TLS, transport and protocol-specific
    // fields are nested differently for each Xray protocol.
    const QString importedRaw = valueString(settings, QStringLiteral("_xrayRawOutbound"));
    if (!importedRaw.isEmpty()) {
        QJsonParseError rawError;
        const QJsonDocument rawDocument = QJsonDocument::fromJson(importedRaw.toUtf8(), &rawError);
        if (rawError.error != QJsonParseError::NoError || !rawDocument.isObject()) {
            *error = QStringLiteral("Imported Xray outbound JSON is invalid: %1").arg(rawError.errorString());
            return {};
        }
        QJsonObject imported = rawDocument.object();
        const QString importedProtocol = valueString(imported, QStringLiteral("protocol")).toLower();
        if (importedProtocol != server.protocol.toLower()) {
            *error = QStringLiteral("Imported outbound protocol does not match the saved server protocol.");
            return {};
        }
        if (importedProtocol == QStringLiteral("vless")) {
            // Current Xray releases require an explicit encryption value for
            // every VLESS user. Older exports commonly omit it because "none"
            // was implicit, so normalize the imported native outbound.
            QJsonObject importedSettings = imported.value(QStringLiteral("settings")).toObject();
            QJsonArray vnext = importedSettings.value(QStringLiteral("vnext")).toArray();
            for (qsizetype serverIndex = 0; serverIndex < vnext.size(); ++serverIndex) {
                QJsonObject vnextServer = vnext.at(serverIndex).toObject();
                QJsonArray users = vnextServer.value(QStringLiteral("users")).toArray();
                for (qsizetype userIndex = 0; userIndex < users.size(); ++userIndex) {
                    QJsonObject user = users.at(userIndex).toObject();
                    if (user.value(QStringLiteral("encryption")).toString().trimmed().isEmpty()) {
                        user.insert(QStringLiteral("encryption"), QStringLiteral("none"));
                        users.replace(userIndex, user);
                    }
                }
                vnextServer.insert(QStringLiteral("users"), users);
                vnext.replace(serverIndex, vnextServer);
            }
            importedSettings.insert(QStringLiteral("vnext"), vnext);
            imported.insert(QStringLiteral("settings"), importedSettings);
        }
        imported.insert(QStringLiteral("tag"), tag);
        return imported;
    }

    QJsonObject outbound{{QStringLiteral("tag"),tag}};
    const QString protocol=server.protocol.toLower();
    if(protocol==QStringLiteral("vless")){
        const QString userId=valueString(settings,QStringLiteral("user"),valueString(settings,QStringLiteral("uuid")));
        if(QUuid::fromString(userId).isNull()){*error=QStringLiteral("VLESS requires a valid user UUID.");return {};}
        const QString security=valueString(settings,QStringLiteral("securityType"),valueString(settings,QStringLiteral("security")));
        if(security==QStringLiteral("reality")&&(valueString(settings,QStringLiteral("pbk"),valueString(settings,QStringLiteral("publicKey"))).isEmpty()||valueString(settings,QStringLiteral("sni")).isEmpty())){*error=QStringLiteral("VLESS Reality requires a public key and server name.");return {};}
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
        const QString id=valueString(settings,QStringLiteral("id"),valueString(settings,QStringLiteral("uuid")));
        if(QUuid::fromString(id).isNull()){*error=QStringLiteral("VMess requires a valid user UUID.");return {}; }
        const QString alterId=valueString(settings,QStringLiteral("aid"),valueString(settings,QStringLiteral("alterId"),QStringLiteral("0")));
        bool ok=false;const int aid=alterId.toInt(&ok);
        QJsonObject user{{QStringLiteral("id"),id},{QStringLiteral("alterId"),ok?aid:0},
                         {QStringLiteral("security"),valueString(settings,QStringLiteral("scy"),valueString(settings,QStringLiteral("security"),QStringLiteral("auto")))}};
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
        const QString user=valueString(settings,QStringLiteral("user"),valueString(settings,QStringLiteral("username")));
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
        if (i == 0) {
            const QJsonObject firstSettings = outbound.value(QStringLiteral("settings")).toObject();
            const QJsonObject firstStream = outbound.value(QStringLiteral("streamSettings")).toObject();
            const QJsonObject firstSockopt = firstStream.value(QStringLiteral("sockopt")).toObject();
            const bool hasUnresolvedDialer =
                !valueString(firstSockopt, QStringLiteral("dialerProxy")).isEmpty() ||
                !outbound.value(QStringLiteral("proxySettings")).toObject().isEmpty() ||
                !firstSettings.value(QStringLiteral("proxySettings")).toObject().isEmpty() ||
                !settingsDocument.object().value(QStringLiteral("dialerServerIds")).toArray().isEmpty();
            if (hasUnresolvedDialer) {
                return {false, {}, QStringLiteral(
                    "The selected Xray outbound requires a dial-through dependency that is missing from this Chain. "
                    "Select its imported Chain or include the entry hop before this outbound.")};
            }
        }
        if(i>0){
            const QString previousHopTag = QStringLiteral("chain-%1").arg(i-1);

            // Legacy proxySettings and transport-layer sockopt.dialerProxy are
            // distinct Xray mechanisms. Preserve the mechanism from an imported
            // outbound and only remap its referenced tag.
            QJsonObject outboundSettings = outbound.value(QStringLiteral("settings")).toObject();
            const QJsonObject topLevelLegacyProxy = outbound.value(QStringLiteral("proxySettings")).toObject();
            const QJsonObject nestedLegacyProxy = outboundSettings.value(QStringLiteral("proxySettings")).toObject();
            if (!topLevelLegacyProxy.isEmpty() && !nestedLegacyProxy.isEmpty() &&
                topLevelLegacyProxy != nestedLegacyProxy) {
                return {false, {}, QStringLiteral("Imported outbound contains conflicting top-level and nested proxySettings.")};
            }
            const QJsonObject legacyProxy = !topLevelLegacyProxy.isEmpty()
                ? topLevelLegacyProxy : nestedLegacyProxy;
            if (!legacyProxy.isEmpty() &&
                !legacyProxy.value(QStringLiteral("transportLayer")).toBool(false)) {
                return {false, {}, QStringLiteral(
                    "This imported Chain uses legacy Layer-7 proxySettings, which current Xray releases have removed. "
                    "Only proxySettings with transportLayer=true can be migrated safely to sockopt.dialerProxy.")};
            }

            // Xray 26.9+ rejects proxySettings entirely. Its legacy
            // transportLayer=true mode is the old spelling of L4 chaining;
            // migrate either historical storage location to dialerProxy.
            outboundSettings.remove(QStringLiteral("proxySettings"));
            outbound.insert(QStringLiteral("settings"), outboundSettings);
            QJsonObject stream = outbound.value(QStringLiteral("streamSettings")).toObject();
            QJsonObject sockopt = stream.value(QStringLiteral("sockopt")).toObject();
            sockopt.insert(QStringLiteral("dialerProxy"), previousHopTag);
            stream.insert(QStringLiteral("sockopt"), sockopt);
            outbound.insert(QStringLiteral("streamSettings"), stream);
            outbound.remove(QStringLiteral("proxySettings"));
        }
        if(i==chain.size()-1)outbounds.prepend(outbound);else outbounds.append(outbound);
    }
    const QJsonObject options=QJsonDocument::fromJson(instance.optionsJson.toUtf8()).object();
    QString fragmentError;
    if (!addXrayFragment(&outbounds, options, &fragmentError)) return {false, {}, fragmentError};
    outbounds.append(QJsonObject{{QStringLiteral("tag"),QStringLiteral("direct")},
        {QStringLiteral("protocol"),QStringLiteral("freedom")},{QStringLiteral("settings"),QJsonObject{}}});
    outbounds.append(QJsonObject{{QStringLiteral("tag"),QStringLiteral("block")},
        {QStringLiteral("protocol"),QStringLiteral("blackhole")},{QStringLiteral("settings"),QJsonObject{}}});
    const QString listenError=validateListenPolicy(options);
    if(!listenError.isEmpty())return {false,{},listenError};
    const QString listen=options.value(QStringLiteral("listen")).toString(QStringLiteral("127.0.0.1"));
    const QString user=options.value(QStringLiteral("user")).toString();
    const bool sniff=options.value(QStringLiteral("sniffing")).toBool(true);
    if(options.value(QStringLiteral("mux")).toBool(false)){
        for(qsizetype i=0;i<outbounds.size();++i){
            QJsonObject outbound=outbounds.at(i).toObject();
            if(outbound.value(QStringLiteral("tag")).toString()!=QStringLiteral("proxy"))continue;
            outbound.insert(QStringLiteral("mux"),QJsonObject{{QStringLiteral("enabled"),true},{QStringLiteral("concurrency"),options.value(QStringLiteral("muxConcurrency")).toInt(8)}});
            outbounds.replace(i,outbound);
        }
    }
    QJsonObject socksInbound{
        {QStringLiteral("tag"),QStringLiteral("socks-in")},
        {QStringLiteral("listen"),listen},
        {QStringLiteral("port"),instance.socksPort},
        {QStringLiteral("protocol"),QStringLiteral("mixed")},
        {QStringLiteral("sniffing"),QJsonObject{{QStringLiteral("enabled"),sniff},{QStringLiteral("routeOnly"),options.value(QStringLiteral("routeOnly")).toBool(false)},
            {QStringLiteral("destOverride"),QJsonArray{QStringLiteral("http"),QStringLiteral("tls"),QStringLiteral("quic")}}}}
    };
    QJsonObject socksSettings{{QStringLiteral("auth"),user.isEmpty()?QStringLiteral("noauth"):QStringLiteral("password")},{QStringLiteral("udp"),options.value(QStringLiteral("udp")).toBool(true)}};
    QJsonObject httpSettings;
    if(!user.isEmpty()){
        const QJsonArray accounts{QJsonObject{{QStringLiteral("user"),user},{QStringLiteral("pass"),options.value(QStringLiteral("pass")).toString()}}};
        socksSettings.insert(QStringLiteral("accounts"),accounts);
        httpSettings.insert(QStringLiteral("accounts"),accounts);
    }
    socksInbound.insert(QStringLiteral("settings"),socksSettings);
    const QJsonObject httpInbound{
        {QStringLiteral("tag"),QStringLiteral("http-in")},
        {QStringLiteral("listen"),listen},
        {QStringLiteral("port"),instance.httpPort},
        {QStringLiteral("protocol"),QStringLiteral("http")},
        {QStringLiteral("sniffing"),socksInbound.value(QStringLiteral("sniffing"))},
        {QStringLiteral("settings"),httpSettings}
    };
    const DnsPolicyResult dnsPolicy = DnsPolicy::build(instance.dnsJson);
    if (!dnsPolicy.ok) return {false, {}, QStringLiteral("Invalid DNS policy: %1").arg(dnsPolicy.error)};
    if (!dnsPolicy.xrayError.isEmpty())
        return {false, {}, QStringLiteral("DNS policy is not supported by Xray: %1").arg(dnsPolicy.xrayError)};
    QJsonParseError routingError;const auto customRules=QJsonDocument::fromJson(instance.routingRulesJson.toUtf8(),&routingError);
    if(routingError.error!=QJsonParseError::NoError||!customRules.isArray())return {false,{},QStringLiteral("Instance routing rules must be a JSON array.")};
    QJsonArray routingRules;
    for(const auto& rule:customRules.array()){if(!rule.isObject())return {false,{},QStringLiteral("Every routing rule must be a JSON object.")};routingRules.append(rule);}
    routingRules.append(QJsonObject{{QStringLiteral("type"),QStringLiteral("field")},{QStringLiteral("inboundTag"),QJsonArray{QStringLiteral("socks-in"),QStringLiteral("http-in")}},{QStringLiteral("outboundTag"),QStringLiteral("proxy")}});
    const quint16 apiPort=static_cast<quint16>(instance.socksPort+20000);
    // Counters are read from the metrics endpoint (/debug/vars); see fetchInstanceStats().
    const QJsonObject api{{QStringLiteral("tag"),QStringLiteral("Metrics")},
        {QStringLiteral("listen"),QStringLiteral("127.0.0.1:")+QString::number(apiPort)}};
    const QJsonObject policy{{QStringLiteral("system"),QJsonObject{
        {QStringLiteral("statsInboundUplink"),true},{QStringLiteral("statsInboundDownlink"),true},
        {QStringLiteral("statsOutboundUplink"),true},{QStringLiteral("statsOutboundDownlink"),true}
    }}};
    QJsonObject config{
        {QStringLiteral("dns"),dnsPolicy.xray},
        {QStringLiteral("log"),QJsonObject{{QStringLiteral("loglevel"),instance.logLevel==LogLevel::Debug?QStringLiteral("debug"):instance.logLevel==LogLevel::Info?QStringLiteral("info"):instance.logLevel==LogLevel::Error?QStringLiteral("error"):QStringLiteral("warning")}}},
        {QStringLiteral("metrics"),api},
        {QStringLiteral("stats"),QJsonObject{}},
        {QStringLiteral("policy"),policy},
        {QStringLiteral("inbounds"),QJsonArray{socksInbound,httpInbound}},
        {QStringLiteral("outbounds"),outbounds},
        {QStringLiteral("routing"),QJsonObject{{QStringLiteral("domainStrategy"),options.value(QStringLiteral("domainStrategy")).toString(QStringLiteral("AsIs"))},{QStringLiteral("rules"),routingRules}}}
    };
    const auto validation=XrayAdapter().validateConfig(QJsonDocument(config).toJson(QJsonDocument::Compact));
    if(!validation.valid)return {false,{},validation.error};
    return {true,QJsonDocument(config),{}};
}
} // namespace coredeck
