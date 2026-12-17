#pragma once
#include "core/core_adapter.h"
namespace coredeck {
class SingBoxAdapter final : public CoreAdapter {
public:
    [[nodiscard]] CoreType type() const noexcept override;
    [[nodiscard]] QString displayName() const override;
    [[nodiscard]] QString executableName() const override;
    [[nodiscard]] QStringList argumentsForConfig(const QString& configPath) const override;
    [[nodiscard]] ConfigValidationResult validateConfig(const QByteArray& json) const override;
    [[nodiscard]] QString findExecutable(const QString& applicationDirectory = {}) const;
};
} // namespace coredeck
