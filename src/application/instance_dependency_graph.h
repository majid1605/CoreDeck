#pragma once

#include "domain/instance.h"
#include "domain/profile.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QSet>
#include <QStringList>

#include <algorithm>
#include <functional>

namespace coredeck {

struct InstanceDependencyResult {
    QList<QUuid> startOrder; // upstream Instances first; root is excluded
    QString error;
    [[nodiscard]] bool ok() const noexcept { return error.isEmpty(); }
};

struct ServerInstanceDependencies {
    QList<QUuid> instanceIds;
    QString error;
};

[[nodiscard]] inline ServerInstanceDependencies collectServerInstanceDependencies(
    const QList<Server>& profileServers, const Instance& instance) {
    if (instance.serverId.isNull()) return {};
    const auto findServer = [&](const QUuid& id) -> const Server* {
        const auto it = std::find_if(profileServers.cbegin(), profileServers.cend(),
            [&](const Server& server) { return server.id == id; });
        return it == profileServers.cend() ? nullptr : &*it;
    };

    const Server* selected = findServer(instance.serverId);
    if (!selected) return {{}, QStringLiteral("The selected Server is missing while resolving Instance dependencies.")};

    QList<QUuid> selectedIds;
    if (selected->protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0) {
        QJsonParseError error;
        const QJsonDocument document = QJsonDocument::fromJson(selected->settingsJson.toUtf8(), &error);
        if (error.error != QJsonParseError::NoError || !document.isObject())
            return {{}, QStringLiteral("The selected Chain definition is invalid.")};
        const QJsonArray ids = document.object().value(QStringLiteral("serverIds")).toArray();
        for (const QJsonValue& value : ids) {
            if (!value.isString() || QUuid(value.toString()).isNull())
                return {{}, QStringLiteral("The selected Chain contains an invalid Server ID.")};
            selectedIds.append(QUuid(value.toString()));
        }
    } else {
        selectedIds.append(selected->id);
    }

    QSet<QUuid> visitedServers;
    QSet<QUuid> visitingServers;
    QSet<QUuid> dependencies;
    std::function<bool(const QUuid&)> visitServer;
    visitServer = [&](const QUuid& serverId) -> bool {
        if (visitedServers.contains(serverId)) return true;
        if (visitingServers.contains(serverId)) return false;
        const Server* server = findServer(serverId);
        if (!server) return false;
        visitingServers.insert(serverId);

        QJsonParseError parseError;
        const QJsonDocument settings = QJsonDocument::fromJson(
            server->settingsJson.trimmed().isEmpty() ? QByteArrayLiteral("{}") : server->settingsJson.toUtf8(),
            &parseError);
        if (parseError.error != QJsonParseError::NoError || !settings.isObject()) return false;
        const QJsonObject object = settings.object();
        const QString instanceRef = object.value(QStringLiteral("coreDeckInstanceId")).toString().trimmed();
        if (!instanceRef.isEmpty()) {
            const QUuid target(instanceRef);
            if (target.isNull()) return false;
            dependencies.insert(target);
        }

        const QJsonValue dialerValue = object.value(QStringLiteral("dialerServerIds"));
        if (!dialerValue.isUndefined()) {
            if (!dialerValue.isArray()) return false;
            for (const QJsonValue& value : dialerValue.toArray()) {
                if (!value.isString()) return false;
                const QUuid dialerId(value.toString());
                if (dialerId.isNull() || !visitServer(dialerId)) return false;
            }
        }
        visitingServers.remove(serverId);
        visitedServers.insert(serverId);
        return true;
    };

    for (const QUuid& id : selectedIds) {
        if (!visitServer(id))
            return {{}, QStringLiteral("A selected Server has an invalid or missing Instance/dial-through dependency.")};
    }

    ServerInstanceDependencies result;
    result.instanceIds = dependencies.values();
    std::sort(result.instanceIds.begin(), result.instanceIds.end(),
        [](const QUuid& left, const QUuid& right) {
            return left.toString(QUuid::WithoutBraces) < right.toString(QUuid::WithoutBraces);
        });
    return result;
}

[[nodiscard]] inline InstanceDependencyResult resolveInstanceStartOrder(
    const QList<Instance>& instances,
    const QHash<QUuid, QList<QUuid>>& dependencies,
    const QUuid& root,
    const QHash<QUuid, QString>& nodeErrors = {}) {
    const auto findInstance = [&](const QUuid& id) -> const Instance* {
        const auto it = std::find_if(instances.cbegin(), instances.cend(),
            [&](const Instance& instance) { return instance.id == id; });
        return it == instances.cend() ? nullptr : &*it;
    };
    if (root.isNull() || !findInstance(root))
        return {{}, QStringLiteral("The root Instance for dependency resolution does not exist.")};

    QHash<QUuid, int> state;
    QList<QUuid> order;
    QList<QUuid> stack;
    QString error;
    std::function<bool(const QUuid&)> visit;
    visit = [&](const QUuid& id) -> bool {
        if (!findInstance(id)) {
            error = QStringLiteral("A Chain references missing CoreDeck Instance %1.")
                .arg(id.toString(QUuid::WithoutBraces));
            return false;
        }
        if (!nodeErrors.value(id).isEmpty()) {
            error = nodeErrors.value(id);
            return false;
        }
        if (state.value(id) == 2) return true;
        if (state.value(id) == 1) {
            QStringList cycle;
            const int start = stack.indexOf(id);
            for (int i = qMax(0, start); i < stack.size(); ++i)
                cycle.append(stack.at(i).toString(QUuid::WithoutBraces).left(8));
            cycle.append(id.toString(QUuid::WithoutBraces).left(8));
            error = QStringLiteral("Circular Instance dependency: %1").arg(cycle.join(QStringLiteral(" → ")));
            return false;
        }
        state.insert(id, 1);
        stack.append(id);
        for (const QUuid& dependency : dependencies.value(id)) {
            if (!visit(dependency)) return false;
        }
        stack.removeLast();
        state.insert(id, 2);
        if (id != root) order.append(id);
        return true;
    };

    if (!visit(root)) return {{}, error};
    return {order, {}};
}

struct InstanceStopOrderResult {
    QList<QUuid> stopOrder; // dependents first; upstream dependencies last
    QStringList errors;
    [[nodiscard]] bool ok() const noexcept { return errors.isEmpty(); }
};

[[nodiscard]] inline InstanceStopOrderResult resolveInstanceStopOrder(
    const QList<Instance>& instances,
    const QHash<QUuid, QList<QUuid>>& dependencies)
{
    InstanceStopOrderResult result;
    QList<QUuid> upstreamFirst;
    QSet<QUuid> appended;
    for (const Instance& instance : instances) {
        const InstanceDependencyResult start = resolveInstanceStartOrder(instances, dependencies, instance.id);
        if (!start.ok()) {
            result.errors.append(start.error);
            if (!appended.contains(instance.id)) {
                upstreamFirst.append(instance.id);
                appended.insert(instance.id);
            }
            continue;
        }
        for (const QUuid& dependency : start.startOrder) {
            if (!appended.contains(dependency)) {
                upstreamFirst.append(dependency);
                appended.insert(dependency);
            }
        }
        if (!appended.contains(instance.id)) {
            upstreamFirst.append(instance.id);
            appended.insert(instance.id);
        }
    }
    // A partial order is not a safe shutdown plan. If any node has a
    // missing dependency or cycle, callers must choose an explicit all-stop
    // fallback instead of stopping only the prefix we happened to resolve.
    if (!result.errors.isEmpty()) {
        result.stopOrder.clear();
        return result;
    }
    std::reverse(upstreamFirst.begin(), upstreamFirst.end());
    result.stopOrder = upstreamFirst;
    return result;
}

[[nodiscard]] inline QSet<QUuid> collectDependentInstanceIds(
    const QList<Instance>& instances,
    const QHash<QUuid, QList<QUuid>>& dependencies,
    const QUuid& root)
{
    QSet<QUuid> affected{root};
    bool changed = true;
    while (changed) {
        changed = false;
        for (const Instance& instance : instances) {
            if (affected.contains(instance.id)) continue;
            for (const QUuid& dependency : dependencies.value(instance.id)) {
                if (affected.contains(dependency)) {
                    affected.insert(instance.id);
                    changed = true;
                    break;
                }
            }
        }
    }
    return affected;
}

} // namespace coredeck
