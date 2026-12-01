#include "core/subscription_payload_decoder.h"
#include <QRegularExpression>

namespace coredeck {
namespace {
QString withoutBom(QString value){
    if(value.startsWith(QChar(0xfeff)))value.remove(0,1);
    return value.trimmed();
}
bool containsShareLink(const QString& text){
    static const QRegularExpression scheme(
        QStringLiteral(R"((?:vless|vmess|trojan|ss|socks(?:5h?)?|http|hysteria2|hy2|tuic|anytls|naive(?:\+https|\+quic)?)://)"),
        QRegularExpression::CaseInsensitiveOption);
    return scheme.match(text).hasMatch();
}
}
QString SubscriptionPayloadDecoder::decode(const QByteArray& payload){
    const QString raw=withoutBom(QString::fromUtf8(payload));
    if(raw.isEmpty()||containsShareLink(raw))return raw;
    const QByteArray source=raw.toLatin1();QByteArray encoded;encoded.reserve(source.size());
    for(const char ch:source)if(ch!=' '&&ch!='\t'&&ch!='\r'&&ch!='\n')encoded.append(ch);
    if(encoded.isEmpty())return raw;
    while(encoded.size()%4!=0)encoded.append('=');
    QByteArray decoded=QByteArray::fromBase64(encoded,QByteArray::Base64UrlEncoding|QByteArray::AbortOnBase64DecodingErrors);
    if(decoded.isEmpty())
        decoded=QByteArray::fromBase64(encoded,QByteArray::Base64Encoding|QByteArray::AbortOnBase64DecodingErrors);
    if(decoded.isEmpty())return raw;
    const QString candidate=withoutBom(QString::fromUtf8(decoded));
    return containsShareLink(candidate)?candidate:raw;
}
} // namespace coredeck
