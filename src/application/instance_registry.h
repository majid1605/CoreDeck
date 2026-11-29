#pragma once
#include "domain/instance.h"
#include <QList>
#include <QString>
namespace coredeck {
class InstanceRegistry final {
public:
    [[nodiscard]] QList<Instance> all() const;
    [[nodiscard]] const Instance* find(const QUuid& id) const;
    bool add(const Instance& instance,QString* error=nullptr);
    bool update(const Instance& instance,QString* error=nullptr);
    bool remove(const QUuid& id,QString* error=nullptr);
    bool setState(const QUuid& id,InstanceState state,QString* error=nullptr);
private:
    QList<Instance> instances_;
};
} // namespace coredeck
