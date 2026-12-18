#pragma once

#include "domain/instance.h"

#include <QStringList>

namespace coredeck {

[[nodiscard]] inline QStringList coreValidationArguments(CoreType type, const QString& configPath, const QString& homeDirectory = {}) {
    if (type == CoreType::Xray) {
        return {QStringLiteral("run"), QStringLiteral("-test"),
                QStringLiteral("-config"), configPath};
    }
    if (type == CoreType::SingBox) {
        return {QStringLiteral("check"), QStringLiteral("-c"), configPath};
    }
    if (type == CoreType::Concord) {
        QStringList arguments;
        if (!homeDirectory.trimmed().isEmpty())
            arguments << QStringLiteral("-d") << homeDirectory;
        arguments << QStringLiteral("-t") << QStringLiteral("-c") << configPath;
        return arguments;
    }
    return {};
}

} // namespace coredeck
