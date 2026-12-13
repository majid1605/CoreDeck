#pragma once

#include "domain/profile.h"
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonParseError>
#include <QList>
#include <QString>
#include <QMap>
#include <QSet>
#include <optional>

namespace coredeck {

struct ImportedOutbound {
    QString originalTag;
    QString name;
    QString protocol;
    QString address;
    quint16 port{0};
    QString settingsJson;
    QString rawOutboundJson;
    bool selectable{true};
    QString unsupportedReason;
};

struct ImportedChainHop {
    QString outboundTag;
    QStringList dialerProxyTags;
};

struct XrayImportResult {
    bool ok{false};
    QString error;
    QString rawJson;
    QList<ImportedOutbound> outbounds;
    QList<ImportedChainHop> chainHops;
    QMap<QString, QString> tagToServerId;
    QJsonObject dns;
    QJsonObject routing;
    QJsonArray inbounds;
    QJsonObject policy;
    QJsonObject log;
    QStringList warnings;
};

class XrayConfigImporter {
public:
    struct OutboundInfo {
        QString tag;
        QString protocol;
        QString rawJson;
        QJsonObject settings;
        QJsonObject streamSettings;
        QJsonObject proxySettings;
        bool isSelectable;
        QString unsupportedReason;
    };

    XrayImportResult import(const QString& jsonText) const;

private:
    static bool isSupportedProtocol(const QString& protocol);
    static QString classifyUnsupportedProtocol(const QString& protocol);
    static ImportedOutbound createImportedOutbound(const OutboundInfo& info, const QMap<QString, QUuid>& tagToId);
    static void parseOutbound(const QJsonObject& obj, QList<OutboundInfo>& outbounds, QString& error);
    static void extractDependencyGraph(const QList<OutboundInfo>& outbounds, QMap<QString, QStringList>& dialerProxyMap);
    static bool validateNoCycles(const QMap<QString, QStringList>& dialerProxyMap, QString& error);
    static bool validateReferences(const QList<OutboundInfo>& outbounds, const QMap<QString, QStringList>& dialerProxyMap, QString& error);
};

} // namespace coredeck