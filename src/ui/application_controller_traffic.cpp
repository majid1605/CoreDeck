#include "ui/application_controller.h"
#include "infrastructure/storage_paths.h"
#include "runtime/tor_control_client.h"

namespace coredeck {

QVariantList ApplicationController::getTrafficData() const {
    QVariantList result;
    auto instances = instanceRepository_->all();

    for (const auto& instance : instances) {
        QVariantMap map;
        map["instanceId"] = instance.id.toString(QUuid::WithoutBraces);
        map["instanceName"] = instance.name;
        map["uploadTotal"] = trafficCounters_.value(instance.id).first;
        map["downloadTotal"] = trafficCounters_.value(instance.id).second;
        map["uploadCore"] = trafficCoreCounters_.value(instance.id).first;
        map["downloadCore"] = trafficCoreCounters_.value(instance.id).second;
        result.append(map);
    }
    return result;
}

void ApplicationController::refreshTrafficData() {
    auto instances = instanceRepository_->all();
    for (const auto& instance : instances) {
        const Instance* regInstance = instanceRegistry_->find(instance.id);
        if (regInstance && regInstance->state == InstanceState::Running) {
            fetchInstanceStats(instance.id);
        }
    }
    if (torServiceRepository_) {
        const auto service = torServiceRepository_->load();
        const Instance* runtime = service && instanceRegistry_ ? instanceRegistry_->find(service->id) : nullptr;
        if (service && runtime && runtime->state == InstanceState::Running) {
            TorControlClient* control = torControlClientFor(service->id);
            if (!control->isBusy()) control->requestTrafficStats(StoragePaths::torServiceDirectory());
        }
    }
}


QVariantList ApplicationController::getTrafficDataFromUi() const {
    return getTrafficData();
}

void ApplicationController::refreshTrafficDataFromUi() {
    refreshTrafficData();
}


} // namespace coredeck
