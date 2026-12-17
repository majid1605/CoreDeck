#include "core/xray_adapter.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QSettings>

namespace coredeck {
CoreType XrayAdapter::type() const noexcept { return CoreType::Xray; }
QString XrayAdapter::displayName() const { return QStringLiteral("Xray"); }
QString XrayAdapter::executableName() const {
#ifdef Q_OS_WIN
    return QStringLiteral("xray.exe");
#else
    return QStringLiteral("xray");
#endif
}
QStringList XrayAdapter::argumentsForConfig(const QString& configPath) const {
    return {QStringLiteral("run"), QStringLiteral("-c"), configPath};
}
ConfigValidationResult XrayAdapter::validateConfig(const QByteArray& json) const {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError)
        return {false, QStringLiteral("Invalid JSON at byte %1: %2")
            .arg(parseError.offset).arg(parseError.errorString())};
    if (!document.isObject())
        return {false, QStringLiteral("Xray configuration root must be a JSON object.")};
    const QJsonObject root = document.object();
    if (!root.value(QStringLiteral("outbounds")).isArray())
        return {false, QStringLiteral("Xray configuration must contain an outbounds array.")};
    const QJsonArray outbounds = root.value(QStringLiteral("outbounds")).toArray();
    if (outbounds.isEmpty())
        return {false, QStringLiteral("At least one outbound is required.")};
    for (qsizetype i = 0; i < outbounds.size(); ++i) {
        if (!outbounds.at(i).isObject())
            return {false, QStringLiteral("Outbound %1 must be an object.").arg(i)};
        const QJsonObject outbound = outbounds.at(i).toObject();
        if (!outbound.value(QStringLiteral("protocol")).isString() ||
            outbound.value(QStringLiteral("protocol")).toString().isEmpty())
            return {false, QStringLiteral("Outbound %1 is missing a protocol.").arg(i)};
    }
    if (root.contains(QStringLiteral("inbounds")) && !root.value(QStringLiteral("inbounds")).isArray())
        return {false, QStringLiteral("If present, inbounds must be an array.")};
    return {true, {}};
}
QString XrayAdapter::findExecutable(const QString& applicationDirectory) const {
    const QString overridePath = QProcessEnvironment::systemEnvironment()
        .value(QStringLiteral("COREDECK_XRAY_PATH")).trimmed();
    if (!overridePath.isEmpty() && QFileInfo::exists(overridePath) && QFileInfo(overridePath).isFile())
        return QFileInfo(overridePath).absoluteFilePath();
    const QString configuredPath = QSettings().value(QStringLiteral("cores/xrayPath")).toString().trimmed();
    if (!configuredPath.isEmpty() && QFileInfo::exists(configuredPath) && QFileInfo(configuredPath).isFile())
        return QFileInfo(configuredPath).absoluteFilePath();
    if (!applicationDirectory.isEmpty()) {
        const QStringList bundledCandidates{
            QDir(applicationDirectory).filePath(QStringLiteral("cores/") + executableName()),
            QDir(applicationDirectory).filePath(QStringLiteral("../cores/") + executableName())
        };
        for (const QString& bundled : bundledCandidates) {
            const QFileInfo candidate(bundled);
            if (candidate.exists() && candidate.isFile())
                return candidate.absoluteFilePath();
        }
    }
    return QStandardPaths::findExecutable(executableName());
}
} // namespace coredeck
