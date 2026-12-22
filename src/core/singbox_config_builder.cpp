#include "core/singbox_config_builder.h"
#include "core/listen_policy.h"
#include "domain/dns_policy.h"
#include "infrastructure/storage_paths.h"
#include "runtime/warp_manager.h"
#include "core/singbox_adapter.h"
#include "core/singbox_runtime_info.h"
#include <QJsonArray>
#include <QHostAddress>
#include <QCoreApplication>
#include <QUrl>
#include <algorithm>
#include <limits>
#include <utility>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QStringList>
namespace coredeck {
namespace {
QString stringValue(const QJsonObject& o,const QString& k,const QString& fallback={}) {
    const auto v=o.value(k); return v.isString()?v.toString():fallback;
}
bool requireVerifiedSingBoxLx(bool verified, const QString& verificationError, QString* error)
{
    if (verified) return true;
    if (error) *error = verificationError.isEmpty()
        ? QStringLiteral("This feature requires a selected and verified sing-box-lx runtime.")
        : QStringLiteral("The selected sing-box-lx runtime is not verified: %1").arg(verificationError);
    return false;
}
QJsonObject tlsSettings(const QJsonObject& s,const QString& host) {
    QJsonObject tls{{QStringLiteral("enabled"),true}};
    const QString sni=stringValue(s,QStringLiteral("sni"),host);
    if(!sni.isEmpty()) tls.insert(QStringLiteral("server_name"),sni);
    tls.insert(QStringLiteral("insecure"),
        s.value(QStringLiteral("allowInsecure")).toBool(false) || s.value(QStringLiteral("insecure")).toBool(false));
    const QString fp=stringValue(s,QStringLiteral("fp"));
    if(!fp.isEmpty()) tls.insert(QStringLiteral("utls"),QJsonObject{{QStringLiteral("enabled"),true},{QStringLiteral("fingerprint"),fp}});
    const QString alpn=stringValue(s,QStringLiteral("alpn"));
    if(!alpn.isEmpty()) {
        QJsonArray protocols;
        for(const QString& item:alpn.split(QLatin1Char(','),Qt::SkipEmptyParts))
            protocols.append(item.trimmed());
        tls.insert(QStringLiteral("alpn"),protocols);
    }
    return tls;
}
bool applySingBoxTlsFragment(QJsonObject* outbound, const QJsonObject& options, QString* error) {
    if (!outbound || !options.value(QStringLiteral("fragmentEnabled")).toBool(false)) return true;
    const QString outboundType = outbound->value(QStringLiteral("type")).toString();
    // sing-box documents that QUIC supports ECH only; TLS fragmentation is TCP-only.
    if (outboundType == QStringLiteral("hysteria2") || outboundType == QStringLiteral("tuic") ||
        outboundType == QStringLiteral("masque"))
        return true;
    QJsonObject tls = outbound->value(QStringLiteral("tls")).toObject();
    if (tls.isEmpty()) return true;
    const QString mode = options.value(QStringLiteral("fragmentMode")).toString(QStringLiteral("record")).trimmed();
    if (mode != QStringLiteral("segment") && mode != QStringLiteral("disorder") && mode != QStringLiteral("record")) {
        *error = QStringLiteral("sing-box TLS fragment mode must be segment, disorder, or record.");
        return false;
    }
    tls.insert(QStringLiteral("fragment"), mode);
    if (mode == QStringLiteral("segment")) {
        const QString delay = options.value(QStringLiteral("fragmentFallbackDelay")).toString(QStringLiteral("500ms")).trimmed();
        static const QRegularExpression duration(QStringLiteral("^[1-9]\\d*(ms|s|m)$"));
        if (!duration.match(delay).hasMatch()) {
            *error = QStringLiteral("Fragment fallback delay must be a positive duration such as 500ms or 1s.");
            return false;
        }
        tls.insert(QStringLiteral("fragment_fallback_delay"), delay);
    } else {
        tls.remove(QStringLiteral("fragment_fallback_delay"));
    }
    outbound->insert(QStringLiteral("tls"), tls);
    return true;
}
QJsonObject transportSettings(const QJsonObject& s, QString* error) {
    const QString transport=stringValue(s,QStringLiteral("transport"),
        stringValue(s,QStringLiteral("net"),stringValue(s,QStringLiteral("type"),QStringLiteral("tcp")))).toLower();
    QJsonObject result;
    if(transport==QStringLiteral("ws")) {
        QJsonObject headers;
        const QJsonDocument parsed=QJsonDocument::fromJson(stringValue(s,QStringLiteral("wsHeaders"),QStringLiteral("{}")).toUtf8());
        if(parsed.isObject()) headers=parsed.object();
        const QString host=stringValue(s,QStringLiteral("host"),stringValue(s,QStringLiteral("wsHost")));
        if(!host.isEmpty()) headers.insert(QStringLiteral("Host"),host);
        result={{QStringLiteral("type"),QStringLiteral("ws")},
                {QStringLiteral("path"),stringValue(s,QStringLiteral("path"),stringValue(s,QStringLiteral("wsPath"),QStringLiteral("/")))}};
        if(!headers.isEmpty()) result.insert(QStringLiteral("headers"),headers);
    } else if(transport==QStringLiteral("grpc")) {
        result={{QStringLiteral("type"),QStringLiteral("grpc")},
                {QStringLiteral("service_name"),stringValue(s,QStringLiteral("service_name"),
                    stringValue(s,QStringLiteral("serviceName"),stringValue(s,QStringLiteral("grpcService"))))}};
    } else if(transport==QStringLiteral("httpupgrade")) {
        result={{QStringLiteral("type"),QStringLiteral("httpupgrade")},
                {QStringLiteral("path"),stringValue(s,QStringLiteral("path"),stringValue(s,QStringLiteral("h2Path"),QStringLiteral("/")))},
                {QStringLiteral("host"),stringValue(s,QStringLiteral("host"),stringValue(s,QStringLiteral("h2Host")))}};
    } else if(transport==QStringLiteral("xhttp")) {
        const QString mode=stringValue(s,QStringLiteral("xhttpMode"),stringValue(s,QStringLiteral("mode"),QStringLiteral("auto"))).trimmed();
        if(mode!=QStringLiteral("auto") && mode!=QStringLiteral("packet-up") &&
           mode!=QStringLiteral("stream-up") && mode!=QStringLiteral("stream-one")) {
            if(error) *error=QStringLiteral("XHTTP mode must be auto, packet-up, stream-up, or stream-one.");
            return {};
        }
        result={{QStringLiteral("type"),QStringLiteral("xhttp")},{QStringLiteral("mode"),mode}};
        const QString path=stringValue(s,QStringLiteral("path"));
        if(!path.isEmpty()) result.insert(QStringLiteral("path"),path);
        const QString host=stringValue(s,QStringLiteral("xhttpHost"),stringValue(s,QStringLiteral("host")));
        if(!host.isEmpty()) result.insert(QStringLiteral("host"),host);

        auto objectField=[&](const QString& uiKey,const QString& jsonKey)->bool {
            if(!s.contains(uiKey)) return true;
            const QJsonValue value=s.value(uiKey);
            QJsonObject object;
            if(value.isObject()) object=value.toObject();
            else if(value.isString()) {
                const QJsonDocument document=QJsonDocument::fromJson(value.toString().toUtf8());
                if(!document.isObject()) {
                    if(error) *error=QStringLiteral("XHTTP %1 must contain a valid JSON object.").arg(uiKey);
                    return false;
                }
                object=document.object();
            } else {
                if(error) *error=QStringLiteral("XHTTP %1 must be a JSON object.").arg(uiKey);
                return false;
            }
            result.insert(jsonKey,object);
            return true;
        };
        if(!objectField(QStringLiteral("xhttpHeaders"),QStringLiteral("headers")) ||
           !objectField(QStringLiteral("xmux"),QStringLiteral("xmux")))
            return {};

        const QList<QPair<QString,QString>> stringFields{
            {QStringLiteral("sessionPlacement"),QStringLiteral("session_placement")},
            {QStringLiteral("sessionKey"),QStringLiteral("session_key")},
            {QStringLiteral("seqPlacement"),QStringLiteral("seq_placement")},
            {QStringLiteral("seqKey"),QStringLiteral("seq_key")},
            {QStringLiteral("sessionTable"),QStringLiteral("session_table")},
            {QStringLiteral("sessionLength"),QStringLiteral("session_length")},
            {QStringLiteral("uplinkDataPlacement"),QStringLiteral("uplink_data_placement")},
            {QStringLiteral("uplinkDataKey"),QStringLiteral("uplink_data_key")},
            {QStringLiteral("uplinkChunkSize"),QStringLiteral("uplink_chunk_size")},
            {QStringLiteral("uplinkHttpMethod"),QStringLiteral("uplink_http_method")},
            {QStringLiteral("xPaddingBytes"),QStringLiteral("x_padding_bytes")},
            {QStringLiteral("xPaddingPlacement"),QStringLiteral("x_padding_placement")},
            {QStringLiteral("xPaddingKey"),QStringLiteral("x_padding_key")},
            {QStringLiteral("xPaddingHeader"),QStringLiteral("x_padding_header")},
            {QStringLiteral("xPaddingMethod"),QStringLiteral("x_padding_method")},
            {QStringLiteral("scMaxEachPostBytes"),QStringLiteral("sc_max_each_post_bytes")},
            {QStringLiteral("scMinPostsIntervalMs"),QStringLiteral("sc_min_posts_interval_ms")}
        };
        for(const auto& field:stringFields) {
            const QString value=stringValue(s,field.first).trimmed();
            if(!value.isEmpty()) result.insert(field.second,value);
        }

        auto booleanField=[&](const QString& uiKey,const QString& jsonKey)->bool {
            if(!s.contains(uiKey)) return true;
            const QJsonValue value=s.value(uiKey);
            bool parsed=false;
            bool boolean=false;
            if(value.isBool()) { boolean=value.toBool(); parsed=true; }
            else if(value.isString()) {
                const QString text=value.toString().trimmed().toLower();
                if(text==QStringLiteral("true") || text==QStringLiteral("1")) { boolean=true; parsed=true; }
                else if(text==QStringLiteral("false") || text==QStringLiteral("0")) { boolean=false; parsed=true; }
            }
            if(!parsed) {
                if(error) *error=QStringLiteral("XHTTP %1 must be true/false or 1/0.").arg(uiKey);
                return false;
            }
            result.insert(jsonKey,boolean);
            return true;
        };
        if(!booleanField(QStringLiteral("noGrpcHeader"),QStringLiteral("no_grpc_header")) ||
           !booleanField(QStringLiteral("xPaddingObfsMode"),QStringLiteral("x_padding_obfs_mode")))
            return {};

        const auto validRange=[](const QString& value)->bool {
            static const QRegularExpression pattern(QStringLiteral("^(\\d{1,10})(?:-(\\d{1,10}))?$"));
            const auto match=pattern.match(value);
            if(!match.hasMatch()) return false;
            bool firstOk=false,secondOk=true;
            const qlonglong first=match.captured(1).toLongLong(&firstOk);
            const qlonglong last=match.captured(2).isEmpty()?first:match.captured(2).toLongLong(&secondOk);
            return firstOk && secondOk && first>0 && last>=first;
        };
        for(const QString& key:{QStringLiteral("x_padding_bytes"),QStringLiteral("session_length"),
                                QStringLiteral("uplink_chunk_size"),QStringLiteral("sc_max_each_post_bytes"),
                                QStringLiteral("sc_min_posts_interval_ms")}) {
            if(result.contains(key) && !validRange(result.value(key).toString())) {
                if(error) *error=QStringLiteral("XHTTP %1 must be a positive integer or ordered min-max range.").arg(key);
                return {};
            }
        }
        const QString sessionPlacement=stringValue(s,QStringLiteral("sessionPlacement"));
        const QString seqPlacement=stringValue(s,QStringLiteral("seqPlacement"));
        const QString uplinkPlacement=stringValue(s,QStringLiteral("uplinkDataPlacement"));
        const QString paddingPlacement=stringValue(s,QStringLiteral("xPaddingPlacement"));
        const QString method=stringValue(s,QStringLiteral("uplinkHttpMethod")).toUpper();
        const QString paddingMethod=stringValue(s,QStringLiteral("xPaddingMethod"));
        const auto allowed=[](const QString& value,const QStringList& values) {
            return value.isEmpty() || values.contains(value,Qt::CaseInsensitive);
        };
        if(!allowed(sessionPlacement,{QStringLiteral("path"),QStringLiteral("query"),QStringLiteral("header"),QStringLiteral("cookie")}) ||
           !allowed(seqPlacement,{QStringLiteral("path"),QStringLiteral("query"),QStringLiteral("header"),QStringLiteral("cookie")}) ||
           !allowed(uplinkPlacement,{QStringLiteral("auto"),QStringLiteral("body"),QStringLiteral("header"),QStringLiteral("cookie")}) ||
           !allowed(paddingPlacement,{QStringLiteral("cookie"),QStringLiteral("header"),QStringLiteral("query"),QStringLiteral("queryInHeader")}) ||
           !allowed(method,{QStringLiteral("GET"),QStringLiteral("POST")}) ||
           !allowed(paddingMethod,{QStringLiteral("repeat-x"),QStringLiteral("tokenish")})) {
            if(error) *error=QStringLiteral("XHTTP placement, upload method, or padding method contains an unsupported value.");
            return {};
        }
        if(method==QStringLiteral("GET") && mode!=QStringLiteral("packet-up")) {
            if(error) *error=QStringLiteral("XHTTP GET upload method is supported only with packet-up mode.");
            return {};
        }
        if((uplinkPlacement==QStringLiteral("header") || uplinkPlacement==QStringLiteral("cookie")) &&
           mode!=QStringLiteral("packet-up")) {
            if(error) *error=QStringLiteral("XHTTP header/cookie upload placement is supported only with packet-up mode.");
            return {};
        }
        if(!stringValue(s,QStringLiteral("sessionLength")).trimmed().isEmpty() &&
           stringValue(s,QStringLiteral("sessionTable")).trimmed().isEmpty()) {
            if(error) *error=QStringLiteral("XHTTP sessionLength requires sessionTable.");
            return {};
        }
        if(!seqPlacement.isEmpty() && seqPlacement!=QStringLiteral("path") &&
           mode!=QStringLiteral("packet-up")) {
            if(error) *error=QStringLiteral("XHTTP seqPlacement outside path is supported only with packet-up mode.");
            return {};
        }
    }
    return result;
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
bool readDerElement(const QByteArray& der, int* offset, quint8* tag, QByteArray* value)
{
    if (!offset || !tag || !value || *offset < 0 || *offset + 2 > der.size()) return false;
    *tag = static_cast<quint8>(der.at((*offset)++));
    const quint8 firstLength = static_cast<quint8>(der.at((*offset)++));
    quint32 length = 0;
    if ((firstLength & 0x80U) == 0) {
        length = firstLength;
    } else {
        const int lengthBytes = firstLength & 0x7fU;
        if (lengthBytes == 0 || lengthBytes > 4 || *offset + lengthBytes > der.size()) return false;
        if (der.at(*offset) == 0) return false;
        for (int i = 0; i < lengthBytes; ++i)
            length = (length << 8U) | static_cast<quint8>(der.at((*offset)++));
        if (length < 128) return false;
    }
    if (length > static_cast<quint32>(der.size() - *offset)) return false;
    *value = der.mid(*offset, static_cast<qsizetype>(length));
    *offset += static_cast<int>(length);
    return true;
}

bool isP256PrivateKeyDer(const QByteArray& der)
{
    int offset = 0;
    quint8 tag = 0;
    QByteArray sequence;
    if (!readDerElement(der, &offset, &tag, &sequence) || tag != 0x30 || offset != der.size())
        return false;
    int cursor = 0;
    QByteArray value;
    if (!readDerElement(sequence, &cursor, &tag, &value) || tag != 0x02 || value != QByteArray(1, char(1)))
        return false;
    if (!readDerElement(sequence, &cursor, &tag, &value) || tag != 0x04 || value.size() != 32)
        return false;
    // SEC1 ECPrivateKey parameters must identify prime256v1 (P-256).
    QByteArray parameters;
    if (!readDerElement(sequence, &cursor, &tag, &parameters) || tag != 0xa0)
        return false;
    int parameterOffset = 0;
    QByteArray oid;
    if (!readDerElement(parameters, &parameterOffset, &tag, &oid) || tag != 0x06 ||
        parameterOffset != parameters.size() ||
        oid != QByteArray::fromHex("2a8648ce3d030107"))
        return false;
    // The optional publicKey [1] field may follow the curve parameters.
    if (cursor < sequence.size()) {
        QByteArray publicKey;
        if (!readDerElement(sequence, &cursor, &tag, &publicKey) || tag != 0xa1 ||
            cursor != sequence.size())
            return false;
    }
    return cursor == sequence.size();
}

bool isP256PublicKeyDer(const QByteArray& der)
{
    int offset = 0;
    quint8 tag = 0;
    QByteArray sequence;
    if (!readDerElement(der, &offset, &tag, &sequence) || tag != 0x30 || offset != der.size())
        return false;
    int cursor = 0;
    QByteArray algorithm;
    if (!readDerElement(sequence, &cursor, &tag, &algorithm) || tag != 0x30)
        return false;
    int algorithmOffset = 0;
    QByteArray oid;
    if (!readDerElement(algorithm, &algorithmOffset, &tag, &oid) || tag != 0x06 ||
        oid != QByteArray::fromHex("2a8648ce3d0201"))
        return false;
    if (!readDerElement(algorithm, &algorithmOffset, &tag, &oid) || tag != 0x06 ||
        oid != QByteArray::fromHex("2a8648ce3d030107") ||
        algorithmOffset != algorithm.size())
        return false;
    QByteArray bitString;
    if (!readDerElement(sequence, &cursor, &tag, &bitString) || tag != 0x03 ||
        cursor != sequence.size() || bitString.size() != 66 ||
        bitString.at(0) != 0 || static_cast<quint8>(bitString.at(1)) != 0x04)
        return false;
    return true;
}

bool isValidIpPrefix(const QString& input, QAbstractSocket::NetworkLayerProtocol expectedProtocol)
{
    const QStringList parts = input.trimmed().split(QLatin1Char('/'));
    if (parts.isEmpty() || parts.size() > 2) return false;
    QHostAddress address;
    if (!address.setAddress(parts.first())) return false;
    if (address.protocol() != expectedProtocol) return false;
    if (parts.size() == 1) return true;
    bool ok = false;
    const int prefix = parts.at(1).toInt(&ok);
    const int maximum = expectedProtocol == QAbstractSocket::IPv4Protocol ? 32 : 128;
    return ok && prefix >= 0 && prefix <= maximum;
}

QJsonArray stringArray(const QStringList& values) {
    QJsonArray array;for(const auto& value:values)array.append(value);return array;
}
bool parseUint32(const QString& text, quint32* value)
{
    if (!value) return false;
    bool ok = false;
    const qulonglong parsed = text.trimmed().toULongLong(&ok);
    if (!ok || parsed > std::numeric_limits<quint32>::max()) return false;
    *value = static_cast<quint32>(parsed);
    return true;
}

bool parseAwgRangeValue(const QString& text, QJsonValue* output, quint32* minimum = nullptr,
                        quint32* maximum = nullptr)
{
    if (!output) return false;
    const QString normalized = text.trimmed();
    if (normalized.isEmpty()) return false;
    const QStringList parts = normalized.split(QLatin1Char('-'));
    if (parts.size() > 2) return false;
    quint32 first = 0, last = 0;
    if (!parseUint32(parts.first(), &first)) return false;
    last = first;
    if (parts.size() == 2 && !parseUint32(parts.at(1), &last)) return false;
    if (last < first) return false;
    if (minimum) *minimum = first;
    if (maximum) *maximum = last;
    if (parts.size() == 2 && first != last) *output = normalized;
    else *output = static_cast<qint64>(first);
    return true;
}

bool parseBooleanSetting(const QJsonValue& value, bool* result)
{
    if (!result) return false;
    if (value.isBool()) { *result = value.toBool(); return true; }
    if (!value.isString()) return false;
    const QString text = value.toString().trimmed().toLower();
    if (text == QStringLiteral("true") || text == QStringLiteral("1")) { *result = true; return true; }
    if (text == QStringLiteral("false") || text == QStringLiteral("0")) { *result = false; return true; }
    return false;
}

QJsonObject wireGuardEndpoint(const Server& server,const QJsonObject& settings,QString* error,
                               bool lxRuntimeVerified,const QString& lxRuntimeError) {
    const QStringList awgKeys{
        QStringLiteral("jc"),QStringLiteral("jmin"),QStringLiteral("jmax"),
        QStringLiteral("s1"),QStringLiteral("s2"),QStringLiteral("s3"),QStringLiteral("s4"),
        QStringLiteral("h1"),QStringLiteral("h2"),QStringLiteral("h3"),QStringLiteral("h4"),
        QStringLiteral("i1"),QStringLiteral("i2"),QStringLiteral("i3"),QStringLiteral("i4"),QStringLiteral("i5"),
        QStringLiteral("headerProtectionKey"),QStringLiteral("contentPaddingAddition"),
        QStringLiteral("rekeyAfterTime"),QStringLiteral("rekeyTimeout"),QStringLiteral("rejectAfterTime"),
        QStringLiteral("keepaliveTimeout"),QStringLiteral("maxHandshakeAttempts"),
        QStringLiteral("randomTrailers"),QStringLiteral("disableCookies"),
        QStringLiteral("id"),QStringLiteral("ip"),QStringLiteral("ib")};
    const bool hasAwgSettings = std::any_of(awgKeys.cbegin(), awgKeys.cend(),
        [&settings](const QString& key) {
            if (!settings.contains(key)) return false;
            const QJsonValue value = settings.value(key);
            return value.isBool() ? value.toBool() : !value.toString().trimmed().isEmpty();
        });
    const QString awgVersion = stringValue(settings, QStringLiteral("awgVersion")).trimmed().toLower();
    const QStringList awgV3OnlyKeys{
        QStringLiteral("headerProtectionKey"), QStringLiteral("contentPaddingAddition"),
        QStringLiteral("rekeyAfterTime"), QStringLiteral("rekeyTimeout"),
        QStringLiteral("rejectAfterTime"), QStringLiteral("keepaliveTimeout"),
        QStringLiteral("maxHandshakeAttempts"), QStringLiteral("randomTrailers"),
        QStringLiteral("disableCookies")
    };
    const bool hasAwgV3Fields = std::any_of(awgV3OnlyKeys.cbegin(), awgV3OnlyKeys.cend(),
        [&settings](const QString& key) {
            if (!settings.contains(key)) return false;
            const QJsonValue value = settings.value(key);
            return value.isBool() ? true : !value.toString().trimmed().isEmpty();
        });
    if (hasAwgSettings) {
        if (awgVersion != QStringLiteral("2.0") && awgVersion != QStringLiteral("3.x")) {
            *error = QStringLiteral("AmneziaWG parameters require an explicit awgVersion of 2.0 or 3.x; AWG 1.x is not supported by this sing-box-lx build.");
            return {};
        }
        if (awgVersion == QStringLiteral("2.0") && hasAwgV3Fields) {
            *error = QStringLiteral("AWG 3.x-only parameters were supplied for an AWG 2.0 profile. Select 3.x only when the server supports that generation.");
            return {};
        }
        if (!requireVerifiedSingBoxLx(lxRuntimeVerified,lxRuntimeError,error))
            return {};
    }
    const QString privateKey=stringValue(settings,QStringLiteral("privateKey"));
    const QString peerPublicKey=stringValue(settings,QStringLiteral("peerPublicKey"),stringValue(settings,QStringLiteral("publicKey")));
    const QStringList addresses=csvValues(stringValue(settings,QStringLiteral("localAddress")));
    const QStringList allowedIps=csvValues(stringValue(settings,QStringLiteral("allowedIPs"),QStringLiteral("0.0.0.0/0, ::/0")));
    const auto decodeKey=[](const QString& key){return QByteArray::fromBase64(key.toLatin1(),QByteArray::AbortOnBase64DecodingErrors);};
    if(decodeKey(privateKey).size()!=32||decodeKey(peerPublicKey).size()!=32){
        *error=QStringLiteral("WireGuard private and peer public keys must be valid Base64-encoded 32-byte keys.");return {};
    }
    if(addresses.isEmpty()||allowedIps.isEmpty()){
        *error=QStringLiteral("WireGuard requires local interface addresses and peer allowed IP ranges.");return {};
    }
    const QString psk=stringValue(settings,QStringLiteral("preSharedKey"),stringValue(settings,QStringLiteral("presharedKey")));
    if(!psk.isEmpty()&&decodeKey(psk).size()!=32){
        *error=QStringLiteral("WireGuard pre-shared key must be empty or a valid Base64-encoded 32-byte key.");return {};
    }
    const QString keepaliveText=stringValue(settings,QStringLiteral("keepalive"),QStringLiteral("25")).trimmed();
    QJsonValue keepaliveValue;
    if(!parseAwgRangeValue(keepaliveText,&keepaliveValue)) {
        *error=QStringLiteral("WireGuard persistent keepalive must be a non-negative uint32 or an ordered AWG 3.x range.");return {};
    }
    if(keepaliveValue.isString() && (!lxRuntimeVerified || awgVersion != QStringLiteral("3.x"))) {
        *error=QStringLiteral("A ranged persistent keepalive requires an explicitly selected AWG 3.x profile and the verified sing-box-lx runtime.");return {};
    }
    bool mtuOk=false;const int mtu=stringValue(settings,QStringLiteral("mtu"),QStringLiteral("1408")).toInt(&mtuOk);
    if(!mtuOk||mtu<576||mtu>9000){*error=QStringLiteral("WireGuard MTU must be between 576 and 9000.");return {};}
    QJsonObject peer{{QStringLiteral("address"),server.address},{QStringLiteral("port"),static_cast<int>(server.port)},
        {QStringLiteral("public_key"),peerPublicKey},{QStringLiteral("allowed_ips"),stringArray(allowedIps)},
        {QStringLiteral("persistent_keepalive_interval"),keepaliveValue}};
    if(!psk.isEmpty())peer.insert(QStringLiteral("pre_shared_key"),psk);
    QJsonObject endpoint{{QStringLiteral("type"),QStringLiteral("wireguard")},{QStringLiteral("tag"),QStringLiteral("wg-endpoint")},
        {QStringLiteral("system"),false},{QStringLiteral("mtu"),mtu},{QStringLiteral("address"),stringArray(addresses)},
        {QStringLiteral("private_key"),privateKey},{QStringLiteral("peers"),QJsonArray{peer}}};
    if (hasAwgSettings) {
        auto addUInt32 = [&](const QString& key) -> bool {
            if (!settings.contains(key) || settings.value(key).toString().trimmed().isEmpty()) return true;
            quint32 value = 0;
            if (!parseUint32(settings.value(key).toString(), &value)) {
                *error = QStringLiteral("AmneziaWG %1 must be an unsigned 32-bit integer.").arg(key);
                return false;
            }
            endpoint.insert(key, static_cast<qint64>(value));
            return true;
        };
        for (const QString& key : {QStringLiteral("jc"),QStringLiteral("jmin"),QStringLiteral("jmax"),
                                   QStringLiteral("s1"),QStringLiteral("s2"),QStringLiteral("s3"),QStringLiteral("s4")}) {
            if (!addUInt32(key)) return {};
        }
        if (endpoint.contains(QStringLiteral("jmin")) && endpoint.contains(QStringLiteral("jmax")) &&
            endpoint.value(QStringLiteral("jmin")).toDouble() > endpoint.value(QStringLiteral("jmax")).toDouble()) {
            *error = QStringLiteral("AmneziaWG jmin cannot exceed jmax.");
            return {};
        }

        struct HeaderRange { QString key; quint32 minimum; quint32 maximum; };
        QList<HeaderRange> headerRanges;
        for (const QString& key : {QStringLiteral("h1"),QStringLiteral("h2"),QStringLiteral("h3"),QStringLiteral("h4")}) {
            const QString raw = stringValue(settings, key).trimmed();
            if (raw.isEmpty()) continue;
            QJsonValue value;
            quint32 minimum = 0, maximum = 0;
            if (!parseAwgRangeValue(raw, &value, &minimum, &maximum)) {
                *error = QStringLiteral("AmneziaWG %1 must be a uint32 value or an ordered uint32 range.").arg(key);
                return {};
            }
            endpoint.insert(key, value);
            headerRanges.append({key, minimum, maximum});
        }
        for (qsizetype i = 0; i < headerRanges.size(); ++i) {
            for (qsizetype j = i + 1; j < headerRanges.size(); ++j) {
                if (headerRanges.at(i).minimum <= headerRanges.at(j).maximum &&
                    headerRanges.at(j).minimum <= headerRanges.at(i).maximum) {
                    *error = QStringLiteral("AmneziaWG magic-header ranges %1 and %2 overlap.")
                        .arg(headerRanges.at(i).key, headerRanges.at(j).key);
                    return {};
                }
            }
        }

        for (const QString& key : {QStringLiteral("i1"),QStringLiteral("i2"),QStringLiteral("i3"),
                                   QStringLiteral("i4"),QStringLiteral("i5")}) {
            const QString value = stringValue(settings, key).trimmed();
            if (!value.isEmpty()) endpoint.insert(key, value);
        }
        const bool hasMasquerade = settings.contains(QStringLiteral("id")) ||
            settings.contains(QStringLiteral("ip")) || settings.contains(QStringLiteral("ib"));
        const bool hasRawDecoy = settings.contains(QStringLiteral("i1")) || settings.contains(QStringLiteral("i2")) ||
            settings.contains(QStringLiteral("i3")) || settings.contains(QStringLiteral("i4")) ||
            settings.contains(QStringLiteral("i5"));
        if (hasMasquerade && hasRawDecoy) {
            *error = QStringLiteral("AmneziaWG masquerade fields id/ip/ib cannot be combined with manual I1-I5 decoys.");
            return {};
        }
        if (hasMasquerade) {
            const QString masqueradeProtocol = stringValue(settings, QStringLiteral("ip")).trimmed().toLower();
            const QString masqueradeId = stringValue(settings, QStringLiteral("id")).trimmed();
            const QString browser = stringValue(settings, QStringLiteral("ib")).trimmed().toLower();
            if (!QStringList{QStringLiteral("quic"),QStringLiteral("dns"),QStringLiteral("stun"),QStringLiteral("sip")}
                    .contains(masqueradeProtocol)) {
                *error = QStringLiteral("AmneziaWG masquerade ip must be quic, dns, stun, or sip.");
                return {};
            }
            if (masqueradeProtocol == QStringLiteral("quic") && masqueradeId.isEmpty()) {
                *error = QStringLiteral("AmneziaWG quic masquerade requires a valid id domain.");
                return {};
            }
            if (!masqueradeId.isEmpty()) {
                static const QRegularExpression domainPattern(
                    QStringLiteral("^(?=.{1,253}$)[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?(?:\\.[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?)*$"));
                if (!domainPattern.match(masqueradeId).hasMatch()) {
                    *error = QStringLiteral("AmneziaWG masquerade id must be a valid DNS hostname.");
                    return {};
                }
            }
            if (!browser.isEmpty() && (masqueradeProtocol != QStringLiteral("quic") ||
                !QStringList{QStringLiteral("chrome"),QStringLiteral("firefox"),QStringLiteral("curl")}.contains(browser))) {
                *error = QStringLiteral("AmneziaWG ib supports chrome, firefox, or curl only with ip=quic.");
                return {};
            }
            endpoint.insert(QStringLiteral("ip"), masqueradeProtocol);
            if (!masqueradeId.isEmpty()) endpoint.insert(QStringLiteral("id"), masqueradeId);
            if (!browser.isEmpty()) endpoint.insert(QStringLiteral("ib"), browser);
        }

        const QString hpKey = stringValue(settings, QStringLiteral("headerProtectionKey")).trimmed();
        if (!hpKey.isEmpty()) {
            const QByteArray keyBytes = QByteArray::fromBase64(hpKey.toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
            if (keyBytes.size() != 32) {
                *error = QStringLiteral("AmneziaWG 3.x headerProtectionKey must be Base64-encoded 32-byte key material.");
                return {};
            }
            for (const QString& key : {QStringLiteral("s1"),QStringLiteral("s2"),QStringLiteral("s3"),QStringLiteral("s4")}) {
                if (!endpoint.contains(key) || endpoint.value(key).toDouble() < 12) {
                    *error = QStringLiteral("AmneziaWG 3.x headerProtectionKey requires %1 to be at least 12.").arg(key);
                    return {};
                }
            }
            endpoint.insert(QStringLiteral("header_protection_key"), hpKey);
        }

        const QList<QPair<QString,QString>> rangedFields{
            {QStringLiteral("contentPaddingAddition"),QStringLiteral("content_padding_addition")},
            {QStringLiteral("rekeyAfterTime"),QStringLiteral("rekey_after_time")},
            {QStringLiteral("rekeyTimeout"),QStringLiteral("rekey_timeout")},
            {QStringLiteral("rejectAfterTime"),QStringLiteral("reject_after_time")},
            {QStringLiteral("keepaliveTimeout"),QStringLiteral("keepalive_timeout")},
            {QStringLiteral("maxHandshakeAttempts"),QStringLiteral("max_handshake_attempts")}
        };
        for (const auto& field : rangedFields) {
            const QString raw = stringValue(settings, field.first).trimmed();
            if (raw.isEmpty()) continue;
            QJsonValue value;
            if (!parseAwgRangeValue(raw, &value)) {
                *error = QStringLiteral("AmneziaWG 3.x %1 must be a uint32 value or ordered uint32 range.").arg(field.first);
                return {};
            }
            endpoint.insert(field.second, value);
        }

        for (const auto& field : {qMakePair(QStringLiteral("randomTrailers"),QStringLiteral("random_trailers")),
                                  qMakePair(QStringLiteral("disableCookies"),QStringLiteral("disable_cookies"))}) {
            if (!settings.contains(field.first)) continue;
            bool value = false;
            if (!parseBooleanSetting(settings.value(field.first), &value)) {
                *error = QStringLiteral("AmneziaWG %1 must be true or false.").arg(field.first);
                return {};
            }
            endpoint.insert(field.second, value);
        }
    }

    const QString reserved=stringValue(settings,QStringLiteral("reserved"));
    if(!reserved.isEmpty()){
        const QStringList bytes=csvValues(reserved);
        if(bytes.size()!=3){*error=QStringLiteral("WireGuard reserved must contain exactly three comma-separated bytes.");return {};}
        QJsonArray values;for(const auto& byte:bytes){bool ok=false;const int value=byte.toInt(&ok);if(!ok||value<0||value>255){*error=QStringLiteral("WireGuard reserved values must be between 0 and 255.");return {};}values.append(value);}
        peer.insert(QStringLiteral("reserved"),values);endpoint.insert(QStringLiteral("peers"),QJsonArray{peer});
    }
    return endpoint;
}
QJsonObject proxyOutbound(const Server& server,const QJsonObject& sourceSettings,QString* error,const QString& tag,
                          bool lxRuntimeVerified,const QString& lxRuntimeError) {
    const QString protocol=server.protocol.toLower();
    QJsonObject s=sourceSettings;
    QString endpointAddress=server.address;
    int endpointPort=static_cast<int>(server.port);
    if(protocol==QStringLiteral("masque") && s.value(QStringLiteral("warpManaged")).toBool()) {
        QString accountError;
        const QJsonObject account=WarpManager::loadStoredAccount(StoragePaths::dataDirectory(),&accountError);
        if(account.isEmpty()) {*error=accountError;return {};}
        QSettings warpPrefs;
        const QString endpointMode=warpPrefs.value(QStringLiteral("warp/endpointMode"),QStringLiteral("auto")).toString().trimmed().toLower();
        if(endpointMode==QStringLiteral("manual")) {
            endpointAddress=warpPrefs.value(QStringLiteral("warp/manualEndpoint")).toString().trimmed();
            endpointPort=warpPrefs.value(QStringLiteral("warp/manualEndpointPort"),443).toInt();
        } else if(endpointMode==QStringLiteral("auto")) {
            endpointAddress=warpPrefs.value(QStringLiteral("warp/autoEndpoint")).toString().trimmed();
            if(!endpointAddress.isEmpty()) {
                endpointPort=warpPrefs.value(QStringLiteral("warp/autoEndpointPort"),443).toInt();
            } else {
                endpointAddress=stringValue(account,QStringLiteral("endpointV4"));
                if(endpointAddress.isEmpty()) endpointAddress=stringValue(account,QStringLiteral("endpointV6"));
                endpointPort=443;
            }
        } else {
            *error=QStringLiteral("WARP endpoint mode must be auto or manual.");return {};
        }
        QHostAddress endpoint;
        if(endpointAddress.isEmpty() || !endpoint.setAddress(endpointAddress) || endpointPort<1 || endpointPort>65535) {
            *error=QStringLiteral("The selected WARP MASQUE endpoint must be a valid IP address and port.");return {};
        }
        s.insert(QStringLiteral("privateKey"),account.value(QStringLiteral("privateKey")));
        s.insert(QStringLiteral("publicKey"),account.value(QStringLiteral("endpointPublicKey")));
        s.insert(QStringLiteral("ip"),account.value(QStringLiteral("addressV4")));
        s.insert(QStringLiteral("ipv6"),account.value(QStringLiteral("addressV6")));
        s.insert(QStringLiteral("vhttp"),warpPrefs.value(QStringLiteral("warp/vhttp"),QStringLiteral("auto")).toString());
        s.insert(QStringLiteral("sni"),warpPrefs.value(QStringLiteral("warp/sni"),QStringLiteral("www.cloudflare.com")).toString());
        s.insert(QStringLiteral("uri"),warpPrefs.value(QStringLiteral("warp/uri"),QStringLiteral("https://cloudflareaccess.com")).toString());
        s.insert(QStringLiteral("mtu"),warpPrefs.value(QStringLiteral("warp/mtu"),1280).toInt());
    }
    QJsonObject out{{QStringLiteral("tag"),tag},
                    {QStringLiteral("server"),endpointAddress},
                    {QStringLiteral("server_port"),endpointPort}};
    if(protocol==QStringLiteral("vless")||protocol==QStringLiteral("vmess")||protocol==QStringLiteral("trojan")) {
        const QString transport=stringValue(s,QStringLiteral("transport"),stringValue(s,QStringLiteral("net"),stringValue(s,QStringLiteral("type"),QStringLiteral("tcp")))).toLower();
        if(transport==QStringLiteral("xhttp") && !requireVerifiedSingBoxLx(lxRuntimeVerified,lxRuntimeError,error))
            return {};
        if(transport==QStringLiteral("xhttp") &&
           stringValue(s,QStringLiteral("flow")).contains(QStringLiteral("vision"),Qt::CaseInsensitive)) {
            *error=QStringLiteral("XHTTP transport is incompatible with XTLS-Vision flow.");
            return {};
        }
    }
    if(protocol==QStringLiteral("masque")) {
        if(!requireVerifiedSingBoxLx(lxRuntimeVerified,lxRuntimeError,error))
            return {};
        const auto decodeKey=[](const QString& value) {
            return QByteArray::fromBase64(value.toLatin1(),QByteArray::AbortOnBase64DecodingErrors);
        };
        const QString privateKey=stringValue(s,QStringLiteral("privateKey"));
        const QString publicKey=stringValue(s,QStringLiteral("publicKey"));
        const QByteArray privateDer=decodeKey(privateKey);
        const QByteArray publicDer=decodeKey(publicKey);
        if(!isP256PrivateKeyDer(privateDer) || !isP256PublicKeyDer(publicDer)) {
            *error=QStringLiteral("WARP MASQUE requires a valid P-256 SEC1 private key and P-256 PKIX public key, both Base64-encoded DER.");return {};
        }

        const QString ip=stringValue(s,QStringLiteral("ip"));
        const QString ipv6=stringValue(s,QStringLiteral("ipv6"));
        if(ip.isEmpty() && ipv6.isEmpty()) {
            *error=QStringLiteral("WARP MASQUE requires at least one assigned tunnel address: IPv4 or IPv6.");return {};
        }
        if(!ip.isEmpty() && !isValidIpPrefix(ip,QAbstractSocket::IPv4Protocol)) {
            *error=QStringLiteral("WARP MASQUE IPv4 address must be a valid IPv4 address or CIDR prefix.");return {};
        }
        if(!ipv6.isEmpty() && !isValidIpPrefix(ipv6,QAbstractSocket::IPv6Protocol)) {
            *error=QStringLiteral("WARP MASQUE IPv6 address must be a valid IPv6 address or CIDR prefix.");return {};
        }

        const QString vhttp=stringValue(s,QStringLiteral("vhttp"),QStringLiteral("auto")).toLower();
        if(vhttp!=QStringLiteral("auto") && vhttp!=QStringLiteral("h3") && vhttp!=QStringLiteral("h2")) {
            *error=QStringLiteral("MASQUE vhttp must be auto, h3, or h2.");return {};
        }
        const QString profile=stringValue(s,QStringLiteral("profile"),QStringLiteral("cloudflare"));
        if(profile!=QStringLiteral("cloudflare")) {
            *error=QStringLiteral("Only the Cloudflare WARP MASQUE profile is currently supported.");return {};
        }
        const QString uri=stringValue(s,QStringLiteral("uri"),QStringLiteral("https://cloudflareaccess.com"));
        const QUrl connectUri(uri);
        if(!connectUri.isValid() || connectUri.scheme().compare(QStringLiteral("https"),Qt::CaseInsensitive)!=0 ||
           connectUri.host().isEmpty() || !connectUri.userInfo().isEmpty()) {
            *error=QStringLiteral("WARP MASQUE uri must be a valid HTTPS CONNECT-IP request URI.");return {};
        }
        const QString sni=stringValue(s,QStringLiteral("sni"),QStringLiteral("www.cloudflare.com"));
        if(sni.trimmed().isEmpty()) {
            *error=QStringLiteral("WARP MASQUE TLS server_name cannot be empty unless disable_sni is explicitly configured.");return {};
        }

        int mtu=1280;
        if(s.contains(QStringLiteral("mtu"))) {
            const QJsonValue mtuValue=s.value(QStringLiteral("mtu"));
            bool mtuOk=false;
            if(mtuValue.isDouble()) {
                const double numericMtu=mtuValue.toDouble();
                mtu=mtuValue.toInt(-1);
                mtuOk=(static_cast<double>(mtu)==numericMtu);
            } else if(mtuValue.isString()) {
                mtu=mtuValue.toString().trimmed().toInt(&mtuOk);
            }
            if(!mtuOk || mtu<576 || mtu>16000) {
                *error=QStringLiteral("MASQUE MTU must be an integer between 576 and 16000.");return {};
            }
        }

        QStringList networkList{QStringLiteral("tcp"),QStringLiteral("udp")};
        if(s.value(QStringLiteral("networkList")).isArray()) {
            networkList.clear();
            for(const QJsonValue& value:s.value(QStringLiteral("networkList")).toArray()) {
                if(!value.isString()) {*error=QStringLiteral("MASQUE networkList entries must be tcp or udp.");return {};}
                networkList.append(value.toString().trimmed().toLower());
            }
        } else if(s.value(QStringLiteral("networkList")).isString()) {
            networkList=csvValues(s.value(QStringLiteral("networkList")).toString());
            for(QString& item:networkList) item=item.toLower();
        }
        networkList.removeDuplicates();
        if(networkList.isEmpty() || std::any_of(networkList.cbegin(),networkList.cend(),
            [](const QString& item){return item!=QStringLiteral("tcp") && item!=QStringLiteral("udp");})) {
            *error=QStringLiteral("MASQUE networkList must contain tcp, udp, or both.");return {};
        }

        out.insert(QStringLiteral("type"),QStringLiteral("masque"));
        out.insert(QStringLiteral("profile"),profile);
        out.insert(QStringLiteral("vhttp"),vhttp);
        out.insert(QStringLiteral("uri"),uri);
        out.insert(QStringLiteral("private_key"),privateKey);
        out.insert(QStringLiteral("public_key"),publicKey);
        if(!ip.isEmpty()) out.insert(QStringLiteral("ip"),ip);
        if(!ipv6.isEmpty()) out.insert(QStringLiteral("ipv6"),ipv6);
        out.insert(QStringLiteral("mtu"),mtu);
        out.insert(QStringLiteral("network_list"),stringArray(networkList));
        out.insert(QStringLiteral("tls"),QJsonObject{{QStringLiteral("server_name"),sni}});
        if(s.contains(QStringLiteral("idleTimeout"))) {
            const QString idle=stringValue(s,QStringLiteral("idleTimeout")).trimmed();
            if(!idle.isEmpty() && idle!=QStringLiteral("0") && idle!=QStringLiteral("0s") &&
               idle!=QStringLiteral("off")) {
                static const QRegularExpression duration(QStringLiteral("^-?[0-9]+(?:\\.[0-9]+)?(?:ns|us|µs|ms|s|m|h)$"));
                if(!duration.match(idle).hasMatch()) {
                    *error=QStringLiteral("MASQUE idleTimeout must be a Go duration such as 30s or 5m, or off.");return {};
                }
                if(!idle.startsWith(QLatin1Char('-'))) out.insert(QStringLiteral("idle_timeout"),idle);
            }
        }
        if(s.contains(QStringLiteral("keepAlivePeriod"))) {
            const QString keepAlive=stringValue(s,QStringLiteral("keepAlivePeriod")).trimmed();
            static const QRegularExpression duration(QStringLiteral("^-?[0-9]+(?:\\.[0-9]+)?(?:ns|us|µs|ms|s|m|h)$"));
            if(!keepAlive.isEmpty() && !duration.match(keepAlive).hasMatch()) {
                *error=QStringLiteral("MASQUE keepAlivePeriod must be a Go duration such as 30s or -1s.");return {};
            }
            if(!keepAlive.isEmpty() && vhttp==QStringLiteral("h2")) {
                *error=QStringLiteral("MASQUE keepAlivePeriod is a QUIC setting and cannot be used with vhttp=h2.");return {};
            }
            if(!keepAlive.isEmpty()) out.insert(QStringLiteral("keep_alive_period"),keepAlive);
        }
        if(s.contains(QStringLiteral("udpFragment"))) {
            const QJsonValue fragmentValue=s.value(QStringLiteral("udpFragment"));
            bool fragmentAllowed=true;
            if(fragmentValue.isBool()) fragmentAllowed=fragmentValue.toBool();
            else if(fragmentValue.isString()) {
                const QString text=fragmentValue.toString().trimmed().toLower();
                if(text==QStringLiteral("false") || text==QStringLiteral("0")) fragmentAllowed=false;
                else if(text!=QStringLiteral("true") && text!=QStringLiteral("1")) {
                    *error=QStringLiteral("MASQUE udpFragment must be true or false.");return {};
                }
            } else {
                *error=QStringLiteral("MASQUE udpFragment must be true or false.");return {};
            }
            out.insert(QStringLiteral("udp_fragment"),fragmentAllowed);
        }
    } else if(protocol==QStringLiteral("vless")) {
        const QString uuid=stringValue(s,QStringLiteral("uuid"),stringValue(s,QStringLiteral("user")));
        if(QUuid::fromString(uuid).isNull()){*error=QStringLiteral("VLESS requires a valid UUID.");return {};}
        out.insert(QStringLiteral("type"),QStringLiteral("vless"));
        out.insert(QStringLiteral("uuid"),uuid);
        const QString flow=stringValue(s,QStringLiteral("flow"));
        if(!flow.isEmpty())out.insert(QStringLiteral("flow"),flow);
        const QString security=stringValue(s,QStringLiteral("securityType"),stringValue(s,QStringLiteral("security"),QStringLiteral("tls")));
        if(security==QStringLiteral("tls")||security==QStringLiteral("reality")) {
            out.insert(QStringLiteral("tls"),tlsSettings(s,server.address));
            if(security==QStringLiteral("reality")) {
                QJsonObject reality=out.value(QStringLiteral("tls")).toObject();
                QJsonObject realitySettings{
                    {QStringLiteral("enabled"),true},
                    {QStringLiteral("public_key"),stringValue(s,QStringLiteral("publicKey"),stringValue(s,QStringLiteral("pbk")))},
                    {QStringLiteral("short_id"),stringValue(s,QStringLiteral("shortId"),stringValue(s,QStringLiteral("sid")))}
                };
                const QString keyShare=stringValue(s,QStringLiteral("realityKeyShare"));
                if(!keyShare.isEmpty()) {
                    if(!requireVerifiedSingBoxLx(lxRuntimeVerified,lxRuntimeError,error))
                        return {};
                    if(keyShare!=QStringLiteral("hybrid") && keyShare!=QStringLiteral("classical")) {
                        *error=QStringLiteral("REALITY key share must be hybrid or classical.");return {};
                    }
                    realitySettings.insert(QStringLiteral("key_share"),keyShare);
                }
                reality.insert(QStringLiteral("reality"),realitySettings);
                out.insert(QStringLiteral("tls"),reality);
            }
        }
        QString transportError;
        const QJsonObject transport=transportSettings(s,&transportError);
        if(!transportError.isEmpty()) {*error=transportError;return {};}
        if(!transport.isEmpty())out.insert(QStringLiteral("transport"),transport);
    } else if(protocol==QStringLiteral("vmess")) {
        const QString uuid=stringValue(s,QStringLiteral("uuid"),stringValue(s,QStringLiteral("id")));
        if(QUuid::fromString(uuid).isNull()){*error=QStringLiteral("VMess requires a valid UUID.");return {};}
        bool aidOk=false;
        const int alterId=stringValue(s,QStringLiteral("alterId"),stringValue(s,QStringLiteral("aid"),QStringLiteral("0"))).toInt(&aidOk);
        if(!aidOk||alterId<0){*error=QStringLiteral("VMess alterId must be a non-negative integer.");return {};}
        out.insert(QStringLiteral("type"),QStringLiteral("vmess"));
        out.insert(QStringLiteral("uuid"),uuid);
        out.insert(QStringLiteral("alter_id"),alterId);
        // "scy" is the cipher key of vmess:// share links.
        out.insert(QStringLiteral("security"),stringValue(s,QStringLiteral("security"),stringValue(s,QStringLiteral("scy"),QStringLiteral("auto"))));
        const QString security=stringValue(s,QStringLiteral("securityType"),QStringLiteral("tls"));
        if(security==QStringLiteral("tls")||security==QStringLiteral("reality"))
            out.insert(QStringLiteral("tls"),tlsSettings(s,server.address));
        QString transportError;
        const QJsonObject transport=transportSettings(s,&transportError);
        if(!transportError.isEmpty()) {*error=transportError;return {};}
        if(!transport.isEmpty())out.insert(QStringLiteral("transport"),transport);
    } else if(protocol==QStringLiteral("trojan")) {
        const QString password=stringValue(s,QStringLiteral("password"),stringValue(s,QStringLiteral("user")));
        if(password.isEmpty()){*error=QStringLiteral("Trojan requires a password.");return {};}
        out.insert(QStringLiteral("type"),QStringLiteral("trojan"));
        out.insert(QStringLiteral("password"),password);
        out.insert(QStringLiteral("tls"),tlsSettings(s,server.address));
        QString transportError;
        const QJsonObject transport=transportSettings(s,&transportError);
        if(!transportError.isEmpty()) {*error=transportError;return {};}
        if(!transport.isEmpty())out.insert(QStringLiteral("transport"),transport);
    } else if(protocol==QStringLiteral("shadowsocks")) {
        const QString method=stringValue(s,QStringLiteral("method"));
        const QString password=stringValue(s,QStringLiteral("password"));
        if(method.isEmpty()||password.isEmpty()){*error=QStringLiteral("Shadowsocks requires a method and password.");return {};}
        out.insert(QStringLiteral("type"),QStringLiteral("shadowsocks"));
        out.insert(QStringLiteral("method"),method);
        out.insert(QStringLiteral("password"),password);
    } else if(protocol==QStringLiteral("socks")||protocol==QStringLiteral("http")) {
        out.insert(QStringLiteral("type"),protocol);
        const QString username=stringValue(s,QStringLiteral("username"),stringValue(s,QStringLiteral("user")));
        const QString password=stringValue(s,QStringLiteral("password"));
        if(!username.isEmpty())out.insert(QStringLiteral("username"),username);
        if(!password.isEmpty())out.insert(QStringLiteral("password"),password);
        if(protocol==QStringLiteral("http")&&stringValue(s,QStringLiteral("securityType"))==QStringLiteral("tls"))
            out.insert(QStringLiteral("tls"),tlsSettings(s,server.address));
    } else if(protocol==QStringLiteral("shadowtls")) {
        bool versionOk=false;
        const int version=stringValue(s,QStringLiteral("version"),QStringLiteral("3")).toInt(&versionOk);
        if(!versionOk||version<1||version>3){*error=QStringLiteral("ShadowTLS version must be 1, 2, or 3.");return {};}
        if(version>1&&stringValue(s,QStringLiteral("password")).isEmpty()){
            *error=QStringLiteral("ShadowTLS versions 2 and 3 require a password.");return {};
        }
        out.insert(QStringLiteral("type"),QStringLiteral("shadowtls"));
        out.insert(QStringLiteral("version"),version);
        if(version>1)out.insert(QStringLiteral("password"),stringValue(s,QStringLiteral("password")));
        out.insert(QStringLiteral("tls"),tlsSettings(s,server.address));
    } else if(protocol==QStringLiteral("ssh")) {
        const QString username=stringValue(s,QStringLiteral("username"),QStringLiteral("root"));
        const QString password=stringValue(s,QStringLiteral("password"));
        const QString privateKey=stringValue(s,QStringLiteral("privateKey"));
        if(password.isEmpty()&&privateKey.isEmpty()){
            *error=QStringLiteral("SSH requires a password or private key.");return {};
        }
        out.insert(QStringLiteral("type"),QStringLiteral("ssh"));
        out.insert(QStringLiteral("user"),username);
        if(!password.isEmpty())out.insert(QStringLiteral("password"),password);
        if(!privateKey.isEmpty())out.insert(QStringLiteral("private_key"),privateKey);
        const QString passphrase=stringValue(s,QStringLiteral("passphrase"));
        if(!passphrase.isEmpty())out.insert(QStringLiteral("private_key_passphrase"),passphrase);
    } else if(protocol==QStringLiteral("hysteria2")) {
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
    } else if(protocol==QStringLiteral("ssh")) {
        const QString user=stringValue(s,QStringLiteral("user")),password=stringValue(s,QStringLiteral("password")),key=stringValue(s,QStringLiteral("privateKeyPath"));
        if(user.isEmpty()||(password.isEmpty()&&key.isEmpty())){*error=QStringLiteral("SSH requires a user and a password or private key file.");return {};}
        out.insert(QStringLiteral("type"),QStringLiteral("ssh"));out.insert(QStringLiteral("user"),user);
        if(!password.isEmpty())out.insert(QStringLiteral("password"),password);
        if(!key.isEmpty())out.insert(QStringLiteral("private_key_path"),key);
    } else if(protocol==QStringLiteral("shadowtls")) {
        // Shadowsocks carried by a ShadowTLS v3 outbound, added next to this one by build().
        if(stringValue(s,QStringLiteral("password")).isEmpty()||stringValue(s,QStringLiteral("ssPassword")).isEmpty()){*error=QStringLiteral("ShadowTLS requires its password and the Shadowsocks password.");return {};}
        out.insert(QStringLiteral("type"),QStringLiteral("shadowsocks"));
        out.insert(QStringLiteral("method"),stringValue(s,QStringLiteral("ssMethod"),QStringLiteral("2022-blake3-aes-128-gcm")));
        out.insert(QStringLiteral("password"),stringValue(s,QStringLiteral("ssPassword")));
        out.insert(QStringLiteral("detour"),tag+QStringLiteral("-stls"));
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
SingBoxConfigBuilder::SingBoxConfigBuilder(RuntimeProbe runtimeProbe)
    : runtimeProbe_(std::move(runtimeProbe))
{
}

SingBoxConfigBuildResult SingBoxConfigBuilder::build(const Instance& instance,const QList<Server>& chain,const QString& apiSecret) const {
    if(!instance.hasValidIdentity())return {false,{},QStringLiteral("Instance identity is invalid.")};
    if(instance.socksPort==0||instance.socksPort>45535||instance.httpPort==0||instance.socksPort==instance.httpPort)
        return {false,{},QStringLiteral("Instance local SOCKS/HTTP ports are invalid.")};
    if(chain.isEmpty())return {false,{},QStringLiteral("At least one server is required.")};
    bool lxRuntimeVerified = false;
    QString lxRuntimeError;
    if (QSettings().value(QStringLiteral("cores/useSingBoxLx"), false).toBool()) {
        SingBoxRuntimeInfo runtime;
        if (runtimeProbe_) {
            runtime = runtimeProbe_();
        } else {
            const SingBoxAdapter adapter;
            const QString executable = adapter.findExecutable(QCoreApplication::applicationDirPath());
            runtime = SingBoxRuntimeInfo::probe(executable);
        }
        lxRuntimeVerified = runtime.valid && runtime.singBoxLx;
        lxRuntimeError = runtime.error;
    } else {
        lxRuntimeError = QStringLiteral("Enable the sing-box-lx runtime in Core Manager.");
    }
    const bool isWireGuard=chain.size()==1&&chain.first().protocol.compare(QStringLiteral("wireguard"),Qt::CaseInsensitive)==0;
    const QJsonObject options=QJsonDocument::fromJson(instance.optionsJson.toUtf8()).object();
    QJsonArray endpoints;
    if(isWireGuard){
        const auto& server=chain.first();
        if(server.address.trimmed().isEmpty()||server.port==0)return {false,{},QStringLiteral("WireGuard peer endpoint address and port are required.")};
        QJsonParseError parseError;const auto parsed=QJsonDocument::fromJson(server.settingsJson.toUtf8(),&parseError);
        if(parseError.error!=QJsonParseError::NoError||!parsed.isObject())return {false,{},QStringLiteral("WireGuard settings must be valid JSON.")};
        QString error;const auto endpoint=wireGuardEndpoint(server,parsed.object(),&error,lxRuntimeVerified,lxRuntimeError);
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
        QString error;QJsonObject outbound=proxyOutbound(server,parsed.object(),&error,tag,lxRuntimeVerified,lxRuntimeError);
        if(!error.isEmpty())return {false,{},QStringLiteral("Chain node %1: %2").arg(i+1).arg(error)};
        if (!applySingBoxTlsFragment(&outbound, options, &error))
            return {false, {}, QStringLiteral("Chain node %1: %2").arg(i + 1).arg(error)};

        // Multiple managed WARP endpoints become independent MASQUE outbounds
        // behind URLTest. The core probes real HTTPS through each tunnel and
        // changes members after a failed connection; TCP scanning is only a
        // preliminary filter and never claims tunnel health.
        const bool managedWarp = server.protocol.compare(QStringLiteral("masque"), Qt::CaseInsensitive) == 0
            && parsed.object().value(QStringLiteral("warpManaged")).toBool();
        const QSettings warpSettings;
        const QJsonArray autoCandidates = QJsonDocument::fromJson(
            warpSettings.value(QStringLiteral("warp/autoEndpoints")).toString().toUtf8()).array();
        const bool useWarpFailover = managedWarp
            && warpSettings.value(QStringLiteral("warp/endpointMode"), QStringLiteral("auto")).toString().compare(
                QStringLiteral("auto"), Qt::CaseInsensitive) == 0
            && autoCandidates.size() >= 2;
        if (useWarpFailover) {
            QJsonArray candidateTags;
            QSet<QString> seenEndpoints;
            int candidateIndex = 0;
            for (const QJsonValue& value : autoCandidates) {
                if (!value.isObject()) {
                    error = QStringLiteral("Saved automatic WARP endpoint list contains a non-object entry.");
                    return {false, {}, error};
                }
                const QJsonObject candidate = value.toObject();
                const QString host = candidate.value(QStringLiteral("host")).toString().trimmed();
                const QJsonValue portValue = candidate.value(QStringLiteral("port"));
                bool portOk = false;
                const int port = portValue.toVariant().toInt(&portOk);
                QHostAddress address;
                if (!address.setAddress(host) || address.isNull() || address.isMulticast()
                    || address.isBroadcast() || address.isLinkLocal() || address.isLoopback()
                    || address == QHostAddress::AnyIPv4 || address == QHostAddress::AnyIPv6
                    || !portOk || port < 1 || port > 65535) {
                    error = QStringLiteral("Saved automatic WARP endpoint %1 is not a valid unicast IP and port.")
                        .arg(candidateIndex + 1);
                    return {false, {}, error};
                }
                const QString endpointKey = address.toString() + QLatin1Char(':') + QString::number(port);
                if (seenEndpoints.contains(endpointKey)) continue;
                seenEndpoints.insert(endpointKey);
                const QString candidateTag = QStringLiteral("%1-candidate-%2").arg(tag).arg(candidateIndex++);
                QJsonObject candidateOutbound = outbound;
                candidateOutbound.insert(QStringLiteral("tag"), candidateTag);
                candidateOutbound.insert(QStringLiteral("server"), address.toString());
                candidateOutbound.insert(QStringLiteral("server_port"), port);
                if (i > 0) candidateOutbound.insert(QStringLiteral("detour"), QStringLiteral("chain-%1").arg(i - 1));
                outbounds.append(candidateOutbound);
                candidateTags.append(candidateTag);
            }
            if (candidateTags.size() < 2) {
                error = QStringLiteral("Automatic WARP failover requires at least two distinct valid endpoints.");
                return {false, {}, error};
            }
            outbounds.append(QJsonObject{
                {QStringLiteral("type"), QStringLiteral("urltest")},
                {QStringLiteral("tag"), tag},
                {QStringLiteral("outbounds"), candidateTags},
                {QStringLiteral("url"), QStringLiteral("https://www.gstatic.com/generate_204")},
                {QStringLiteral("interval"), QStringLiteral("30s")},
                {QStringLiteral("tolerance"), 50},
                {QStringLiteral("idle_timeout"), QStringLiteral("5m")},
                {QStringLiteral("interrupt_exist_connections"), true}
            });
            continue;
        }

        // The current node is the exit hop; it dials through the previous entry hop.
        if(server.protocol.compare(QStringLiteral("shadowtls"),Qt::CaseInsensitive)==0){
            QJsonObject tls{{QStringLiteral("enabled"),true},{QStringLiteral("server_name"),stringValue(parsed.object(),QStringLiteral("sni"),server.address)},
                {QStringLiteral("utls"),QJsonObject{{QStringLiteral("enabled"),true},{QStringLiteral("fingerprint"),QStringLiteral("chrome")}}}};
            QJsonObject stls{{QStringLiteral("type"),QStringLiteral("shadowtls")},{QStringLiteral("tag"),tag+QStringLiteral("-stls")},{QStringLiteral("server"),server.address},
                {QStringLiteral("server_port"),static_cast<int>(server.port)},{QStringLiteral("version"),3},{QStringLiteral("password"),stringValue(parsed.object(),QStringLiteral("password"))},{QStringLiteral("tls"),tls}};
            if(i>0)stls.insert(QStringLiteral("detour"),QStringLiteral("chain-%1").arg(i-1));
            if (!applySingBoxTlsFragment(&stls, options, &error))
                return {false, {}, QStringLiteral("Chain node %1: %2").arg(i + 1).arg(error)};
            outbounds.append(stls);
        }else if(i>0)outbound.insert(QStringLiteral("detour"),QStringLiteral("chain-%1").arg(i-1));
        outbounds.append(outbound);
    }
    QJsonArray inbounds{
        QJsonObject{{QStringLiteral("type"),QStringLiteral("socks")},{QStringLiteral("tag"),QStringLiteral("socks-in")},{QStringLiteral("listen"),QStringLiteral("127.0.0.1")},{QStringLiteral("listen_port"),instance.socksPort}},
        QJsonObject{{QStringLiteral("type"),QStringLiteral("http")},{QStringLiteral("tag"),QStringLiteral("http-in")},{QStringLiteral("listen"),QStringLiteral("127.0.0.1")},{QStringLiteral("listen_port"),instance.httpPort}}
    };
    const QString listenError=validateListenPolicy(options);
    if(!listenError.isEmpty())return {false,{},listenError};
    const bool tun=options.value(QStringLiteral("tun")).toBool(false);
    for(qsizetype i=0;i<inbounds.size();++i){
        QJsonObject inbound=inbounds.at(i).toObject();
        inbound.insert(QStringLiteral("listen"),options.value(QStringLiteral("listen")).toString(QStringLiteral("127.0.0.1")));
        const QString user=options.value(QStringLiteral("user")).toString();
        if(!user.isEmpty())inbound.insert(QStringLiteral("users"),QJsonArray{QJsonObject{{QStringLiteral("username"),user},{QStringLiteral("password"),options.value(QStringLiteral("pass")).toString()}}});
        inbounds.replace(i,inbound);
    }
    if(tun)inbounds.append(QJsonObject{{QStringLiteral("type"),QStringLiteral("tun")},{QStringLiteral("tag"),QStringLiteral("tun-in")},
        {QStringLiteral("address"),QJsonArray{QStringLiteral("172.19.0.1/30")}},{QStringLiteral("auto_route"),true},{QStringLiteral("strict_route"),true}});
    outbounds.append(QJsonObject{{QStringLiteral("type"),QStringLiteral("direct")},{QStringLiteral("tag"),QStringLiteral("direct")}});
    QJsonArray routeRules;
    // Invalid or unsupported routing input must fail loudly: silently dropping
    // a rule would send traffic through the wrong outbound.
    static const QSet<QString> knownRuleFields{
        QStringLiteral("type"), QStringLiteral("name"), QStringLiteral("remarks"),
        QStringLiteral("domain"), QStringLiteral("ip"), QStringLiteral("port"),
        QStringLiteral("network"), QStringLiteral("outboundTag")};
    // Stored routing is either a bare rule array or an Xray-style object
    // {"domainStrategy":..., "rules":[...]}. domainStrategy has no sing-box
    // counterpart and is not applied; any other top-level key is an error.
    QJsonArray ruleList;
    if (!instance.routingRulesJson.trimmed().isEmpty()) {
        QJsonParseError routingParseError;
        const QJsonDocument routingDocument = QJsonDocument::fromJson(instance.routingRulesJson.toUtf8(), &routingParseError);
        if (routingParseError.error != QJsonParseError::NoError)
            return {false, {}, QStringLiteral("Routing rules are not valid JSON: %1").arg(routingParseError.errorString())};
        if (routingDocument.isArray()) {
            ruleList = routingDocument.array();
        } else if (routingDocument.isObject()) {
            const QJsonObject routingObject = routingDocument.object();
            for (auto key = routingObject.begin(); key != routingObject.end(); ++key) {
                if (key.key() != QStringLiteral("rules") && key.key() != QStringLiteral("domainStrategy"))
                    return {false, {}, QStringLiteral("Routing option '%1' is not supported by sing-box.").arg(key.key())};
            }
            if (routingObject.contains(QStringLiteral("rules")) && !routingObject.value(QStringLiteral("rules")).isArray())
                return {false, {}, QStringLiteral("Routing 'rules' must be an array.")};
            ruleList = routingObject.value(QStringLiteral("rules")).toArray();
        } else {
            return {false, {}, QStringLiteral("Routing rules must be a JSON array or object.")};
        }
    }
    int ruleNumber = 0;
    for (const auto& value : ruleList) {
        ++ruleNumber;
        if (!value.isObject())
            return {false, {}, QStringLiteral("Routing rule %1 must be an object.").arg(ruleNumber)};
        const QJsonObject rule = value.toObject();
        for (auto field = rule.begin(); field != rule.end(); ++field) {
            if (!knownRuleFields.contains(field.key()))
                return {false, {}, QStringLiteral("Routing rule %1 uses field '%2', which sing-box routing does not support in CoreDeck.")
                                       .arg(ruleNumber).arg(field.key())};
        }
        QJsonArray exact, suffix, keyword, cidr;
        for (const auto& d : rule.value(QStringLiteral("domain")).toArray()) {
            const QString s = d.toString();
            if (s.startsWith(QStringLiteral("geosite:"))) return {false, {}, QStringLiteral("geosite: rules are supported with Xray only.")};
            if (s.startsWith(QStringLiteral("domain:"))) suffix.append(s.mid(7));
            else if (s.startsWith(QStringLiteral("full:"))) exact.append(s.mid(5));
            else keyword.append(s);
        }
        for (const auto& ip : rule.value(QStringLiteral("ip")).toArray()) {
            if (ip.toString().startsWith(QStringLiteral("geoip:"))) return {false, {}, QStringLiteral("geoip: rules are supported with Xray only.")};
            cidr.append(ip.toString());
        }
        QJsonObject out;
        if (!exact.isEmpty()) out.insert(QStringLiteral("domain"), exact);
        if (!suffix.isEmpty()) out.insert(QStringLiteral("domain_suffix"), suffix);
        if (!keyword.isEmpty()) out.insert(QStringLiteral("domain_keyword"), keyword);
        if (!cidr.isEmpty()) out.insert(QStringLiteral("ip_cidr"), cidr);
        // Xray port syntax: "443", "80,443", "1000-2000" or a mix.
        const QString portText = rule.value(QStringLiteral("port")).toVariant().toString().trimmed();
        if (!portText.isEmpty()) {
            QJsonArray ports, ranges;
            for (const QString& token : portText.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
                const QString part = token.trimmed();
                const QStringList bounds = part.split(QLatin1Char('-'));
                bool lowOk = false, highOk = true;
                const int low = bounds.value(0).toInt(&lowOk);
                const int high = bounds.size() == 2 ? bounds.value(1).toInt(&highOk) : low;
                if (bounds.size() > 2 || !lowOk || !highOk || low < 1 || high > 65535 || low > high)
                    return {false, {}, QStringLiteral("Routing rule %1 has an invalid port '%2'.").arg(ruleNumber).arg(part)};
                if (bounds.size() == 2) ranges.append(QStringLiteral("%1:%2").arg(low).arg(high));
                else ports.append(low);
            }
            if (!ports.isEmpty()) out.insert(QStringLiteral("port"), ports);
            if (!ranges.isEmpty()) out.insert(QStringLiteral("port_range"), ranges);
        }
        const QString network = rule.value(QStringLiteral("network")).toString().trimmed();
        if (!network.isEmpty()) {
            if (network != QStringLiteral("udp") && network != QStringLiteral("tcp"))
                return {false, {}, QStringLiteral("Routing rule %1 has an unsupported network '%2' (use tcp or udp).").arg(ruleNumber).arg(network)};
            out.insert(QStringLiteral("network"), network);
        }
        if (out.isEmpty())
            return {false, {}, QStringLiteral("Routing rule %1 has no matcher (domain, ip, port or network).").arg(ruleNumber)};
        const QString target = rule.value(QStringLiteral("outboundTag")).toString();
        if (target == QStringLiteral("block")) out.insert(QStringLiteral("action"), QStringLiteral("reject"));
        else if (target == QStringLiteral("proxy") || target == QStringLiteral("direct")) out.insert(QStringLiteral("outbound"), target);
        else return {false, {}, QStringLiteral("Routing rule %1 targets unknown outbound '%2' (use proxy, direct or block).").arg(ruleNumber).arg(target)};
        routeRules.append(out);
    }
    if (tun) {
        routeRules.prepend(QJsonObject{{QStringLiteral("protocol"), QStringLiteral("dns")}, {QStringLiteral("action"), QStringLiteral("hijack-dns")}});
        routeRules.prepend(QJsonObject{{QStringLiteral("action"), QStringLiteral("sniff")}});
    }
    QJsonObject config{
        {QStringLiteral("log"),QJsonObject{{QStringLiteral("level"),instance.logLevel==LogLevel::Debug?QStringLiteral("debug"):instance.logLevel==LogLevel::Info?QStringLiteral("info"):instance.logLevel==LogLevel::Error?QStringLiteral("error"):QStringLiteral("warn")}}},
        {QStringLiteral("inbounds"),inbounds},
        {QStringLiteral("outbounds"),outbounds},
        {QStringLiteral("route"),QJsonObject{{QStringLiteral("final"),isWireGuard?QStringLiteral("wg-endpoint"):QStringLiteral("proxy")},{QStringLiteral("auto_detect_interface"),true},{QStringLiteral("rules"),routeRules}}},
        {QStringLiteral("experimental"),QJsonObject{{QStringLiteral("clash_api"),QJsonObject{
            {QStringLiteral("external_controller"),QStringLiteral("127.0.0.1:%1").arg(static_cast<int>(instance.socksPort)+20000)},
            {QStringLiteral("secret"),apiSecret}
        }}}}
    };
    const DnsPolicyResult dnsPolicy = DnsPolicy::build(instance.dnsJson);
    if (!dnsPolicy.ok) return {false, {}, QStringLiteral("Invalid DNS policy: %1").arg(dnsPolicy.error)};
    if (!dnsPolicy.singBoxError.isEmpty())
        return {false, {}, QStringLiteral("DNS policy is not supported by sing-box: %1").arg(dnsPolicy.singBoxError)};
    // Secure DNS defaults. A DNS server with no explicit detour used to be
    // dialed directly, which leaks queries outside the tunnel. Without an
    // explicit choice it now goes through the "proxy" outbound (WireGuard has
    // no such outbound, so it is left alone). A server the user marked
    // "direct" stays direct and may serve as the bootstrap resolver.
    QJsonObject dnsConfig = dnsPolicy.singBox;
    QJsonArray dnsServers = dnsConfig.value(QStringLiteral("servers")).toArray();
    QString bootstrapTag;
    for (qsizetype i = 0; i < dnsServers.size(); ++i) {
        QJsonObject dnsServer = dnsServers.at(i).toObject();
        if (dnsServer.value(QStringLiteral("type")).toString() == QStringLiteral("local")) continue;
        if (!isWireGuard && !dnsServer.contains(QStringLiteral("detour")))
            dnsServer.insert(QStringLiteral("detour"), QStringLiteral("proxy"));
        QHostAddress literal;
        if (bootstrapTag.isEmpty()
            && dnsServer.value(QStringLiteral("detour")).toString(QStringLiteral("direct")) == QStringLiteral("direct")
            && literal.setAddress(dnsServer.value(QStringLiteral("server")).toString()))
            bootstrapTag = dnsServer.value(QStringLiteral("tag")).toString();
        dnsServers.replace(i, dnsServer);
    }
    dnsConfig.insert(QStringLiteral("servers"), dnsServers);

    // route.default_domain_resolver resolves the proxy server's own hostname.
    // It must not be a server that itself goes through the proxy, or the
    // tunnel can never come up. Prefer the user's direct literal-IP server;
    // otherwise, when an outbound uses a hostname, add a minimal direct
    // bootstrap server that is referenced by nothing except this resolver.
    QString domainResolver = dnsConfig.value(QStringLiteral("final")).toString();
    if (!bootstrapTag.isEmpty()) {
        domainResolver = bootstrapTag;
    } else if (!isWireGuard) {
        bool hostnameOutbound = false;
        for (const auto& node : chain) {
            QHostAddress literal;
            if (!literal.setAddress(node.address.trimmed())) hostnameOutbound = true;
        }
        if (hostnameOutbound) {
            QSet<QString> usedTags;
            for (const QJsonValue& value : dnsServers) usedTags.insert(value.toObject().value(QStringLiteral("tag")).toString());
            QString tag = QStringLiteral("coredeck-bootstrap");
            while (usedTags.contains(tag)) tag += QLatin1Char('_');
            dnsServers.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("udp")},
                                          {QStringLiteral("tag"), tag},
                                          {QStringLiteral("server"), QStringLiteral("1.1.1.1")},
                                          {QStringLiteral("server_port"), 53}});
            dnsConfig.insert(QStringLiteral("servers"), dnsServers);
            domainResolver = tag;
        }
    }
    config.insert(QStringLiteral("dns"), dnsConfig);
    QJsonObject route = config.value(QStringLiteral("route")).toObject();
    route.insert(QStringLiteral("default_domain_resolver"), domainResolver);
    config.insert(QStringLiteral("route"), route);
    if(isWireGuard)config.insert(QStringLiteral("endpoints"),endpoints);
    const auto document=QJsonDocument(config);
    const auto validation=SingBoxAdapter().validateConfig(document.toJson(QJsonDocument::Compact));
    if(!validation.valid)return {false,{},validation.error};
    return {true,document,{}};
}
} // namespace coredeck
