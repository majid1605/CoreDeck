#include "application/profile_defaults.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

namespace coredeck {

void applyProfileNetworkDefaults(Instance& instance, const Profile& profile) {
    if (!profile.dnsJson.trimmed().isEmpty()) {
        const QJsonDocument dns = QJsonDocument::fromJson(profile.dnsJson.toUtf8());
        if (dns.isObject())
            instance.dnsJson = QString::fromUtf8(dns.toJson(QJsonDocument::Compact));
    }

    if (profile.routingRulesJson.trimmed().isEmpty())
        return;
    const QJsonDocument routingDocument = QJsonDocument::fromJson(profile.routingRulesJson.toUtf8());
    if (routingDocument.isArray()) {
        instance.routingRulesJson = QString::fromUtf8(routingDocument.toJson(QJsonDocument::Compact));
        return;
    }
    if (!routingDocument.isObject())
        return;

    const QJsonObject routing = routingDocument.object();
    const QJsonValue rules = routing.value(QStringLiteral("rules"));
    if (rules.isArray())
        instance.routingRulesJson = QString::fromUtf8(QJsonDocument(rules.toArray()).toJson(QJsonDocument::Compact));

    if (routing.value(QStringLiteral("domainStrategy")).isString()) {
        QJsonObject options = QJsonDocument::fromJson(instance.optionsJson.toUtf8()).object();
        options.insert(QStringLiteral("domainStrategy"), routing.value(QStringLiteral("domainStrategy")).toString());
        instance.optionsJson = QString::fromUtf8(QJsonDocument(options).toJson(QJsonDocument::Compact));
    }
}

} // namespace coredeck
