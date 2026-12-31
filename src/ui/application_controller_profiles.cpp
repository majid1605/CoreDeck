#include "ui/application_controller.h"
#include "domain/dns_policy.h"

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

QString ApplicationController::createProfileWithSubscriptionFromUi(const QString& name,
                                                                                 const QString& subscriptionUrl,
                                                                                 int intervalMinutes) {
    if (subscriptionUrl.trimmed().isEmpty())
        return createProfileFromUi(name);

    Profile profile;
    profile.id = QUuid::createUuid();
    const QString requestedName = name.trimmed().isEmpty() ? QStringLiteral("Profile") : name.trimmed();
    profile.name = generateUniqueProfileName(requestedName);

    Subscription subscription;
    subscription.id = QUuid::createUuid();
    subscription.profileId = profile.id;
    subscription.name = requestedName;
    subscription.url = subscriptionUrl.trimmed();
    subscription.updateIntervalMinutes = intervalMinutes;

    if (!profileRepository_->saveProfileAndSubscriptionAtomically(profile, subscription)) {
        emit operationCompleted(false,
            QStringLiteral("Failed to create Profile and Subscription: %1").arg(profileRepository_->lastError()));
        return {};
    }
    if (activeProfileId_.isEmpty())
        setActiveProfileId(profile.id.toString(QUuid::WithoutBraces));
    emit operationCompleted(true, QStringLiteral("Profile and Subscription created"));
    emitUiDataChanged();
    return profile.id.toString(QUuid::WithoutBraces);
}

QString ApplicationController::manualProfileTargetFromUi(const QString& requestedProfileId) {
    const auto availableProfiles = profileRepository_->profiles();
    if (!profileRepository_->lastError().isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Cannot load Profiles: %1").arg(profileRepository_->lastError()));
        return {};
    }

    if (!requestedProfileId.trimmed().isEmpty()) {
        const QUuid requestedId(requestedProfileId);
        const auto found = std::find_if(availableProfiles.cbegin(), availableProfiles.cend(),
            [&](const Profile& profile) { return profile.id == requestedId; });
        if (requestedId.isNull() || found == availableProfiles.cend()) {
            emit operationCompleted(false, QStringLiteral("The requested Profile does not exist."));
            return {};
        }
        return found->id.toString(QUuid::WithoutBraces);
    }

    if (!focusedInstanceId_.isEmpty()) {
        const auto focused = findManagedInstance(QUuid(focusedInstanceId_));
        if (focused.has_value() && !focused->profileId.isNull()) {
            const auto assigned = std::find_if(availableProfiles.cbegin(), availableProfiles.cend(),
                [&](const Profile& profile) { return profile.id == focused->profileId; });
            if (assigned != availableProfiles.cend())
                return assigned->id.toString(QUuid::WithoutBraces);
        }
    }

    if (!availableProfiles.isEmpty())
        return availableProfiles.first().id.toString(QUuid::WithoutBraces);

    return createProfileFromUi(QStringLiteral("My Servers"));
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
    reportProfileReadError();
    if (!profileRepository_->lastError().isEmpty()) {
        result.insert(QStringLiteral("message"), profileRepository_->lastError());
        return result;
    }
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



// Profile-scoped DNS and routing defaults are persisted with the Profile so
// newly-created Instances can inherit them without QML-side JSON mutation.
QVariantMap ApplicationController::getProfileRoutingDns(const QString& profileId) const {
    const QUuid id(profileId);
    if (id.isNull()) return {};
    const auto profiles = profileRepository_->profiles();
    const auto profile = std::find_if(profiles.cbegin(), profiles.cend(),
        [&](const Profile& item) { return item.id == id; });
    if (profile == profiles.cend()) return {};
    return {
        {QStringLiteral("dnsJson"), profile->dnsJson},
        {QStringLiteral("routingRulesJson"), profile->routingRulesJson}
    };
}

bool ApplicationController::saveProfileRoutingDns(const QString& profileId, const QVariantMap& config) {
    const QUuid id(profileId);
    if (id.isNull()) {
        emit operationCompleted(false, QStringLiteral("A valid Profile is required to save DNS and routing defaults."));
        return false;
    }
    auto profiles = profileRepository_->profiles();
    auto profile = std::find_if(profiles.begin(), profiles.end(),
        [&](const Profile& item) { return item.id == id; });
    if (profile == profiles.end()) {
        emit operationCompleted(false, QStringLiteral("Profile not found."));
        return false;
    }

    const QString dnsJson = config.value(QStringLiteral("dnsJson")).toString().trimmed();
    const QString routingJson = config.value(QStringLiteral("routingRulesJson")).toString().trimmed();
    if (!dnsJson.isEmpty()) {
        const DnsPolicyResult policy = DnsPolicy::build(dnsJson);
        if (!policy.ok) {
            emit operationCompleted(false, QStringLiteral("Profile DNS defaults are invalid: %1").arg(policy.error));
            return false;
        }
    }
    if (!routingJson.isEmpty()) {
        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(routingJson.toUtf8(), &parseError);
        if (parseError.error != QJsonParseError::NoError || (!document.isArray() && !document.isObject())) {
            emit operationCompleted(false, QStringLiteral("Profile routing defaults must be a valid JSON array or object."));
            return false;
        }
    }

    profile->dnsJson = dnsJson;
    profile->routingRulesJson = routingJson;
    if (!profileRepository_->saveProfile(*profile)) {
        emit operationCompleted(false, profileRepository_->lastError());
        return false;
    }
    emit operationCompleted(true, QStringLiteral("Profile DNS and routing defaults saved"));
    emitUiDataChanged();
    return true;
}

// Profile Management

void ApplicationController::addProfile() {
    createProfileFromUi(QStringLiteral("Profile"));
}


void ApplicationController::removeProfile(const QString& profileId) {
    const QUuid profileUuid(profileId);
    if (profileUuid.isNull()) {
        emit operationCompleted(false, QStringLiteral("Invalid Profile identifier"));
        return;
    }
    const auto profiles = profileRepository_->profiles();
    const auto profileIt = std::find_if(profiles.cbegin(), profiles.cend(),
        [&](const Profile& profile) { return profile.id == profileUuid; });
    if (profileIt == profiles.cend()) {
        emit operationCompleted(false, QStringLiteral("Profile not found"));
        return;
    }

    QList<Instance> affectedInstances;
    for (const auto& instance : instanceRepository_->all()) {
        if (instance.profileId != profileUuid) continue;
        const Instance* registered = instanceRegistry_->find(instance.id);
        if (registered && registered->state != InstanceState::Stopped && registered->state != InstanceState::Failed) {
            emit operationCompleted(false, QStringLiteral("Stop all Instances using this Profile before removing it"));
            return;
        }
        affectedInstances.append(instance);
    }

    QList<Instance> detachedInstances;
    for (const auto& original : affectedInstances) {
        Instance detached = original;
        detached.profileId = QUuid();
        detached.serverId = QUuid();
        detached.chainServerIds.clear();
        detached.autoStart = false;
        if (!saveManagedInstance(detached)) {
            for (const auto& restore : detachedInstances) {
                if (saveManagedInstance(restore) && instanceRegistry_)
                    instanceRegistry_->update(restore);
            }
            emit operationCompleted(false, QStringLiteral("Failed to detach Instances from the Profile"));
            return;
        }
        if (instanceRegistry_)
            instanceRegistry_->update(detached);
        detachedInstances.append(original);
    }

    if (!profileRepository_->removeProfile(profileUuid)) {
        for (const auto& restore : detachedInstances) {
            if (saveManagedInstance(restore) && instanceRegistry_)
                instanceRegistry_->update(restore);
        }
        emit operationCompleted(false, QStringLiteral("Failed to remove Profile"));
        return;
    }
    if (activeProfileId_ == profileId) {
        const auto remainingProfiles = profileRepository_->profiles();
        setActiveProfileId(remainingProfiles.isEmpty() ? QString()
            : remainingProfiles.first().id.toString(QUuid::WithoutBraces));
    }
    emit operationCompleted(true, QStringLiteral("Profile removed; linked Instances were kept unassigned"));
    emitUiDataChanged();
}
void ApplicationController::duplicateProfile(const QString& profileId) {
    const QUuid profileUuid(profileId);
    const auto profiles = profileRepository_->profiles();
    const auto profileIt = std::find_if(profiles.cbegin(), profiles.cend(),
        [&](const Profile& profile) { return profile.id == profileUuid; });
    if (profileIt == profiles.cend()) {
        emit operationCompleted(false, QStringLiteral("Profile not found"));
        return;
    }

    Profile newProfile = *profileIt;
    newProfile.id = QUuid::createUuid();
    newProfile.name = generateUniqueProfileName(profileIt->name + QStringLiteral(" (copy)"));
    if (!profileRepository_->saveProfile(newProfile)) {
        emit operationCompleted(false, QStringLiteral("Failed to create duplicate Profile"));
        return;
    }

    const auto rollback = [this, &newProfile]() { profileRepository_->removeProfile(newProfile.id); };
    QHash<QUuid, QUuid> subscriptionIds;
    for (const auto& subscription : profileRepository_->subscriptions(profileUuid)) {
        Subscription copy = subscription;
        copy.id = QUuid::createUuid();
        copy.profileId = newProfile.id;
        if (!profileRepository_->saveSubscription(copy)) {
            rollback();
            emit operationCompleted(false, QStringLiteral("Failed to duplicate Profile subscriptions"));
            return;
        }
        subscriptionIds.insert(subscription.id, copy.id);
    }

    const auto servers = profileRepository_->servers(profileUuid);
    if (!profileRepository_->lastError().isEmpty()) {
        rollback();
        emit operationCompleted(false, profileRepository_->lastError());
        return;
    }
    QHash<QUuid, QUuid> serverIds;
    for (const auto& server : servers) serverIds.insert(server.id, QUuid::createUuid());
    for (const auto& server : servers) {
        Server copy = server;
        copy.id = serverIds.value(server.id);
        copy.profileId = newProfile.id;
        if (!copy.subscriptionId.isNull()) {
            if (subscriptionIds.contains(copy.subscriptionId)) copy.subscriptionId = subscriptionIds.value(copy.subscriptionId);
            else copy.subscriptionId = QUuid();
        }
        if (!copy.settingsJson.trimmed().isEmpty()) {
            QJsonParseError parseError;
            const QJsonDocument settingsDocument = QJsonDocument::fromJson(copy.settingsJson.toUtf8(), &parseError);
            if (parseError.error != QJsonParseError::NoError || !settingsDocument.isObject()) {
                rollback();
                emit operationCompleted(false, QStringLiteral("Cannot duplicate Profile: a server has invalid settings JSON"));
                return;
            }
            QJsonObject settings = settingsDocument.object();
            const auto remapArray = [&](const QString& key) {
                if (!settings.contains(key)) return true;
                if (!settings.value(key).isArray()) return false;
                QJsonArray remapped;
                for (const auto& value : settings.value(key).toArray()) {
                    const QUuid oldId(value.toString());
                    if (oldId.isNull() || !serverIds.contains(oldId)) return false;
                    remapped.append(serverIds.value(oldId).toString(QUuid::WithoutBraces));
                }
                settings.insert(key, remapped);
                return true;
            };
            if (!remapArray(QStringLiteral("serverIds"))
                || !remapArray(QStringLiteral("chainServerIds"))
                || !remapArray(QStringLiteral("dialerServerIds"))) {
                rollback();
                emit operationCompleted(false, QStringLiteral("Cannot duplicate Profile: a Chain references a missing server"));
                return;
            }
            for (const QString& key : {QStringLiteral("dialerServerId"), QStringLiteral("chainServerId")}) {
                if (!settings.value(key).isString()) continue;
                const QUuid oldId(settings.value(key).toString());
                if (!oldId.isNull() && !serverIds.contains(oldId)) {
                    rollback();
                    emit operationCompleted(false, QStringLiteral("Cannot duplicate Profile: a dialer references a missing server"));
                    return;
                }
                if (!oldId.isNull()) settings.insert(key, serverIds.value(oldId).toString(QUuid::WithoutBraces));
            }
            copy.settingsJson = QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));
        }
        if (!profileRepository_->saveServer(copy)) {
            rollback();
            emit operationCompleted(false, QStringLiteral("Failed to duplicate Profile servers"));
            return;
        }
    }

    emit operationCompleted(true, QStringLiteral("Profile duplicated with its servers and Chain references"));
    emitUiDataChanged();
}
void ApplicationController::renameProfile(const QString& profileId, const QString& newName) {
    QUuid profileUuid(profileId);
    auto profiles = profileRepository_->profiles();
    Profile profile;
    for (const auto& p : profiles) {
        if (p.id == profileUuid) {
            profile = p;
            break;
        }
    }
    if (profile.id.isNull()) {
        emit operationCompleted(false, "Profile not found");
        return;
    }

    profile.name = newName;

    if (profileRepository_->saveProfile(profile)) {
        emit operationCompleted(true, "Profile renamed");
        emitUiDataChanged();
    } else {
        emit operationCompleted(false, "Failed to rename profile");
    }
}

QVariantMap ApplicationController::getProfileDetails(const QString& profileId) const {
    QUuid profileUuid(profileId);
    auto profiles = profileRepository_->profiles();
    for (const auto& p : profiles) {
        if (p.id == profileUuid) {
            const QString key = p.id.toString(QUuid::WithoutBraces);
            return prepareProfileMap(p, profileRepository_->profileStatistics().value(key),
                                     instanceRepository_->all());
        }
    }
    return {};
}

} // namespace coredeck
