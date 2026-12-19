#pragma once

#include "domain/instance.h"

#include <QByteArray>
#include <QString>

namespace coredeck {

struct CoreValidationResult {
    bool valid{false};
    int exitCode{-1};
    QString output;
    QString error;
};

class CoreValidationRunner final {
public:
    static CoreValidationResult validate(CoreType coreType, const QString& executablePath,
                                         const QByteArray& config, const QString& workingDirectory = {});
    static CoreValidationResult validateFile(CoreType coreType, const QString& executablePath,
                                             const QString& configPath, const QString& workingDirectory = {});
};

} // namespace coredeck
