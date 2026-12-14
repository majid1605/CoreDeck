#pragma once

#include "domain/tor_service.h"
#include <QSqlDatabase>
#include <optional>

namespace coredeck {

// Tor is a singleton application service, stored independently from user Instances.
class TorServiceRepository final {
public:
    explicit TorServiceRepository(const QSqlDatabase& sharedDatabase);
    [[nodiscard]] bool isOpen() const noexcept;
    [[nodiscard]] QString lastError() const;
    [[nodiscard]] std::optional<TorService> load() const;
    bool save(const TorService& service);
    bool remove();
private:
    bool initializeSchema();
    QSqlDatabase database_;
    bool initialized_{false};
    mutable QString lastError_;
};

} // namespace coredeck
