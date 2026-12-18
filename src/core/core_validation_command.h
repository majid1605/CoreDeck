#pragma once

#include "domain/instance.h"

#include <QStringList>

namespace coredeck {

[[nodiscard]] inline QStringList coreValidationArguments(CoreType type, const QString& configPath) {
    if (type == CoreType::Xray) {
        return {QStringLiteral("run"), QStringLiteral("-test"),
                QStringLiteral("-config"), configPath};
    }
    if (type == CoreType::SingBox) {
        return {QStringLiteral("check"), QStringLiteral("-c"), configPath};
    }
    return {};
}

} // namespace coredeck
