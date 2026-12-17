#pragma once
#include "domain/instance.h"
#include <QStringList>

namespace coredeck {
struct ConfigValidationResult {
    bool valid{false};
    QString error;
    [[nodiscard]] explicit operator bool() const noexcept { return valid; }
};
class CoreAdapter {
public:
    virtual ~CoreAdapter() = default;
    [[nodiscard]] virtual CoreType type() const noexcept = 0;
    [[nodiscard]] virtual QString displayName() const = 0;
    [[nodiscard]] virtual QString executableName() const = 0;
    [[nodiscard]] virtual QStringList argumentsForConfig(const QString& configPath) const = 0;
    [[nodiscard]] virtual ConfigValidationResult validateConfig(const QByteArray& json) const = 0;
};
} // namespace coredeck
