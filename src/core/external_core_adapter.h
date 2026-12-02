#pragma once

#include "core/core_adapter.h"

namespace coredeck {

class ExternalCoreAdapter final : public CoreAdapter {
public:
    explicit ExternalCoreAdapter(QString executablePath = {},
                                 QStringList runArguments = {},
                                 QStringList validationArguments = {});

    [[nodiscard]] CoreType type() const noexcept override;
    [[nodiscard]] QString displayName() const override;
    [[nodiscard]] QString executableName() const override;
    [[nodiscard]] QStringList argumentsForConfig(const QString& configPath) const override;
    [[nodiscard]] ConfigValidationResult validateConfig(const QByteArray& json) const override;

    [[nodiscard]] QString findExecutable() const;
    [[nodiscard]] QStringList validationArgumentsForConfig(const QString& configPath) const;
    [[nodiscard]] bool isConfigured() const;

private:
    [[nodiscard]] static QStringList expandTemplate(const QStringList& arguments,
                                                    const QString& configPath);
    QString executablePath_;
    QStringList runArguments_;
    QStringList validationArguments_;
};

} // namespace coredeck
