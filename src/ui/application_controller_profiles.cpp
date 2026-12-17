#include "ui/application_controller.h"

#include <algorithm>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

namespace coredeck {

QString ApplicationController::createProfileFromUi(const QString& name) {
    Profile profile;
    profile.id = QUuid::createUuid();
    const QString requestedName = name.trimmed().isEmpty() ? QStringLiteral("Profile") : name.trimmed();
    profile.name = generateUniqueProfileName(requestedName);
    if (!profileRepository_->saveProfile(profile)) {
        emit operationCompleted(false, QStringLiteral("Failed to create Profile: %1").arg(profileRepository_->lastError()));
        return {};
    }
    if (activeProfileId_.isEmpty())
        setActiveProfileId(profile.id.toString(QUuid::WithoutBraces));
    emit operationCompleted(true, QStringLiteral("Profile created"));
    emitUiDataChanged();
    return profile.id.toString(QUuid::WithoutBraces);
}


QVariantMap ApplicationController::serverDeletionImpactFromUi(const QString& profileId, const QString& serverId) const {
    QVariantMap result;
    result.insert(QStringLiteral("allowed"), false);
    const QUuid profileUuid(profileId);
    const QUuid serverUuid(serverId);
    if (profileUuid.isNull() || serverUuid.isNull()) {
        result.insert(QStringLiteral("message"), QStringLiteral("Invalid Profile or Server identifier."));
        return result;
    }

    const auto servers = profileRepository_->servers(profileUuid);
    const auto target = std::find_if(servers.cbegin(), servers.cend(),
        [&](const Server& server) { return server.id == serverUuid; });
    if (target == servers.cend()) {
        result.insert(QStringLiteral("message"), QStringLiteral("The Server does not belong to the selected Profile."));
        return result;
    }
    result.insert(QStringLiteral("serverName"), target->name);

    QStringList instanceUsers;
    for (const Instance& instance : instanceRepository_->all()) {
        if (instance.profileId != profileUuid)
            continue;
        if (instance.serverId == serverUuid || instance.chainServerIds.contains(serverUuid))
            instanceUsers.append(instance.name);
    }

    QStringList chainUsers;
    for (const Server& candidate : servers) {
        if (candidate.id == serverUuid)
            continue;
        const QJsonDocument document = QJsonDocument::fromJson(candidate.settingsJson.toUtf8());
        if (!document.isObject())
            continue;
        const QJsonObject settings = document.object();
        bool referencesTarget = false;
        for (const QString& key : {QStringLiteral("serverIds"), QStringLiteral("dialerServerIds")}) {
            const QJsonArray dependencies = settings.value(key).toArray();
            for (const QJsonValue& dependency : dependencies) {
                if (QUuid(dependency.toString()) == serverUuid) {
                    referencesTarget = true;
                    break;
                }
            }
            if (referencesTarget)
                break;
        }
        if (referencesTarget)
            chainUsers.append(candidate.name);
    }

    result.insert(QStringLiteral("instances"), instanceUsers);
    result.insert(QStringLiteral("dependentServers"), chainUsers);
    const bool allowed = instanceUsers.isEmpty() && chainUsers.isEmpty();
    result.insert(QStringLiteral("allowed"), allowed);
    if (!allowed) {
        QString message = QStringLiteral("This Server cannot be deleted yet.");
        if (!instanceUsers.isEmpty())
            message += QStringLiteral("\nSelected by Instances: %1. Choose another Server first.")
                .arg(instanceUsers.join(QStringLiteral(", ")));
        if (!chainUsers.isEmpty())
            message += QStringLiteral("\nReferenced by dependent Servers/Chains: %1. Edit or delete those first.")
                .arg(chainUsers.join(QStringLiteral(", ")));
        result.insert(QStringLiteral("message"), message);
    } else {
        result.insert(QStringLiteral("message"), QString());
    }
    return result;
}


} // namespace coredeck
