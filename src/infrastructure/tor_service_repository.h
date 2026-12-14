#pragma once

#include "domain/instance.h"
#include <QSqlDatabase>
#include <optional>

namespace coredeck {

// Tor is a singleton application service, stored independently from user Instances.
class TorServiceRepository final {
public:
    explicit TorServiceRepository(const QSqlDatabase& sharedDatabase);
    [[nodiscard]] bool isOpen() const noexcept;
    [[nodiscard]] QString lastError() const;
    [[nodiscard]] std::optional<Instance> load() const;
    bool save(const Instance& service);
    bool remove();
private:
    bool initializeSchema();
    QSqlDatabase database_;
    mutable QString lastError_;
};

} // namespace coredeck
