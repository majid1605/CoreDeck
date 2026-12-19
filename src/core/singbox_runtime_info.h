#pragma once

#include <QString>
#include <QStringList>

namespace coredeck {

struct SingBoxRuntimeInfo {
    bool valid{false};
    bool singBoxLx{false};
    QString version;
    QStringList buildTags;
    QString error;

    [[nodiscard]] bool supportsFeature(const QString& feature) const;

    [[nodiscard]] static SingBoxRuntimeInfo fromVersionOutput(const QString& output);
    [[nodiscard]] static SingBoxRuntimeInfo probe(const QString& executablePath,
                                                   int timeoutMilliseconds = 5000);
    [[nodiscard]] static QString supportedSingBoxLxVersion();
};

} // namespace coredeck
