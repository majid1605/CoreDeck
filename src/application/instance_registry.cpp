#include "application/instance_registry.h"
#include <algorithm>

namespace coredeck {
QList<Instance> InstanceRegistry::all() const { return instances_; }

const Instance* InstanceRegistry::find(const QUuid& id) const {
    const auto it = std::find_if(instances_.cbegin(), instances_.cend(),
        [&id](const Instance& item) { return item.id == id; });
    return it == instances_.cend() ? nullptr : &(*it);
}

bool InstanceRegistry::add(const Instance& instance, QString* error) {
    const auto fail = [error](const QString& message) {
        if (error) *error = message;
        return false;
    };
    if (!instance.hasValidIdentity())
        return fail(QStringLiteral("Instance must have a valid ID and non-empty name."));
    if (instance.socksPort == 0 || instance.httpPort == 0 ||
        instance.socksPort == instance.httpPort)
        return fail(QStringLiteral("SOCKS and HTTP ports must be valid and different."));
    if (find(instance.id))
        return fail(QStringLiteral("An Instance with this ID already exists."));
    for (const auto& current : instances_) {
        if (current.name.compare(instance.name.trimmed(), Qt::CaseInsensitive) == 0)
            return fail(QStringLiteral("Instance names must be unique."));
        if (current.socksPort == instance.socksPort || current.httpPort == instance.socksPort ||
            current.socksPort == instance.httpPort || current.httpPort == instance.httpPort)
            return fail(QStringLiteral("Instance ports must not overlap."));
    }
    Instance normalized = instance;
    normalized.name = normalized.name.trimmed();
    instances_.append(normalized);
    return true;
}

bool InstanceRegistry::remove(const QUuid& id, QString* error) {
    const auto it = std::find_if(instances_.begin(), instances_.end(),
        [&id](const Instance& item) { return item.id == id; });
    if (it == instances_.end()) {
        if (error) *error = QStringLiteral("Instance was not found.");
        return false;
    }
    if (it->state != InstanceState::Stopped && it->state != InstanceState::Failed) {
        if (error) *error = QStringLiteral("Stop the Instance before removing it.");
        return false;
    }
    instances_.erase(it);
    return true;
}

bool InstanceRegistry::setState(const QUuid& id, InstanceState state, QString* error) {
    auto it = std::find_if(instances_.begin(), instances_.end(),
        [&id](const Instance& item) { return item.id == id; });
    if (it == instances_.end()) {
        if (error) *error = QStringLiteral("Instance was not found.");
        return false;
    }
    it->state = state;
    return true;
}
} // namespace coredeck
