#pragma once

#include <QSqlDatabase>
#include <QString>
#include <QUuid>
#include <optional>

namespace coredeck {

struct TorService {
    QUuid id{QUuid::createUuid()};
    quint16 socksPort{19050};
    quint16 httpPort{19051};
    bool autoStart{false};
    QString optionsJson{QStringLiteral("{}")};
};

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
