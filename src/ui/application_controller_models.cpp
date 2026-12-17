#include "ui/application_controller.h"

namespace coredeck {

QVariantList ApplicationController::prepareProfilesModel() const {
    QVariantList result;
    const auto profiles = profileRepository_->profiles();
    const auto statistics = profileRepository_->profileStatistics();
    const auto instances = instanceRepository_->all();
    result.reserve(profiles.size());

    for (const auto& profile : profiles) {
        const QString key = profile.id.toString(QUuid::WithoutBraces);
        result.append(prepareProfileMap(profile, statistics.value(key), instances));
    }
    return result;
}

QVariantList ApplicationController::prepareServersModel() const {
    QVariantList result;
    if (activeProfileId_.isEmpty()) return result;

    QUuid profileUuid(activeProfileId_);
    auto servers = profileRepository_->servers(profileUuid);
    for (const auto& server : servers) {
        result.append(prepareServerMap(server));
    }
    return result;
}

QVariantList ApplicationController::prepareSubscriptionsModel() const {
    QVariantList result;
    if (activeProfileId_.isEmpty()) return result;

    QUuid profileUuid(activeProfileId_);
    auto subs = profileRepository_->subscriptions(profileUuid);
    const auto serverCounts = profileRepository_->subscriptionServerCounts(profileUuid);
    for (const auto& sub : subs) {
        result.append(prepareSubscriptionMap(sub,
            serverCounts.value(sub.id.toString(QUuid::WithoutBraces), 0)));
    }
    return result;
}



QVariantList ApplicationController::getProfileSubscriptions(const QString& profileId) const {
    QUuid profileUuid(profileId);
    auto subs = profileRepository_->subscriptions(profileUuid);
    const auto serverCounts = profileRepository_->subscriptionServerCounts(profileUuid);
    QVariantList result;
    for (const auto& sub : subs) {
        result.append(prepareSubscriptionMap(sub,
            serverCounts.value(sub.id.toString(QUuid::WithoutBraces), 0)));
    }
    return result;
}

QVariantMap ApplicationController::prepareSubscriptionMap(const Subscription& sub, int serverCount) const {
    QVariantMap map;
    map["id"] = sub.id.toString(QUuid::WithoutBraces);
    map["profileId"] = sub.profileId.toString(QUuid::WithoutBraces);
    map["name"] = sub.name;
    map["url"] = sub.url;
    map["enabled"] = sub.enabled;
    map["lastRefresh"] = sub.lastUpdatedUtc;
    map["refreshInterval"] = sub.updateIntervalMinutes;
    map["serverCount"] = qMax(0, serverCount);
    map["inFlight"] = false;
    return map;
}

} // namespace coredeck
