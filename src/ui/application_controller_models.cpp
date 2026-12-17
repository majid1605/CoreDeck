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
    for (const auto& sub : subs) {
        result.append(prepareSubscriptionMap(sub));
    }
    return result;
}


} // namespace coredeck
