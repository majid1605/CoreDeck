#include "core/singbox_adapter.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QSettings>
#include <QSet>
#include <QStandardPaths>
namespace coredeck {
CoreType SingBoxAdapter::type() const noexcept { return CoreType::SingBox; }
QString SingBoxAdapter::displayName() const { return QStringLiteral("sing-box"); }
QString SingBoxAdapter::executableName() const {
#ifdef Q_OS_WIN
    return QStringLiteral("sing-box.exe");
#else
    return QStringLiteral("sing-box");
#endif
}
QStringList SingBoxAdapter::argumentsForConfig(const QString& path) const {
    return {QStringLiteral("run"), QStringLiteral("-c"), path};
}
ConfigValidationResult SingBoxAdapter::validateConfig(const QByteArray& json) const {
    QJsonParseError error;
    const auto document=QJsonDocument::fromJson(json,&error);
    if(error.error!=QJsonParseError::NoError)
        return {false,QStringLiteral("Invalid sing-box JSON at byte %1: %2").arg(error.offset).arg(error.errorString())};
    if(!document.isObject()) return {false,QStringLiteral("sing-box configuration root must be an object.")};
    const auto root=document.object();
    const auto inbounds=root.value(QStringLiteral("inbounds"));
    if(!inbounds.isUndefined()&&!inbounds.isArray())
        return {false,QStringLiteral("If present, sing-box inbounds must be an array.")};
    const auto outbounds=root.value(QStringLiteral("outbounds"));
    if(!outbounds.isArray()||outbounds.toArray().isEmpty())
        return {false,QStringLiteral("sing-box configuration requires at least one outbound.")};
    QSet<QString> outboundTags;
    for(const auto& item:outbounds.toArray()) {
        if(!item.isObject()) return {false,QStringLiteral("Every sing-box outbound must be an object.")};
        const auto outbound=item.toObject();
        if(outbound.value(QStringLiteral("type")).toString().isEmpty())
            return {false,QStringLiteral("Every sing-box outbound must have a type.")};
        const QString tag=outbound.value(QStringLiteral("tag")).toString();
        if(!tag.isEmpty()) {
            if(outboundTags.contains(tag))
                return {false,QStringLiteral("sing-box outbound tags must be unique: %1").arg(tag)};
            outboundTags.insert(tag);
        }
    }
    const auto endpoints=root.value(QStringLiteral("endpoints"));
    QSet<QString> endpointTags;
    if(!endpoints.isUndefined()&&!endpoints.isArray())
        return {false,QStringLiteral("If present, sing-box endpoints must be an array.")};
    for(const auto& item:endpoints.toArray()) {
        if(!item.isObject()) return {false,QStringLiteral("Every sing-box endpoint must be an object.")};
        const auto endpoint=item.toObject();
        const QString tag=endpoint.value(QStringLiteral("tag")).toString();
        if(!tag.isEmpty()) endpointTags.insert(tag);
    }
    const auto route=root.value(QStringLiteral("route"));
    if(!route.isUndefined()&&!route.isObject())
        return {false,QStringLiteral("If present, sing-box route must be an object.")};
    if(route.isObject()) {
        const auto routeObject=route.toObject();
        if(routeObject.contains(QStringLiteral("rules"))&&!routeObject.value(QStringLiteral("rules")).isArray())
            return {false,QStringLiteral("sing-box route.rules must be an array.")};
        const QString finalTag=routeObject.value(QStringLiteral("final")).toString();
        if(!finalTag.isEmpty()&&!outboundTags.contains(finalTag)&&!endpointTags.contains(finalTag))
            return {false,QStringLiteral("sing-box route.final references an unknown outbound or endpoint: %1").arg(finalTag)};
    }
    return {true,{}};
}

QString SingBoxAdapter::findExecutable(const QString& applicationDirectory) const {
    if (QSettings().value(QStringLiteral("cores/useSingBoxLx"), false).toBool()) {
        const QString lxOverride = QProcessEnvironment::systemEnvironment().value(QStringLiteral("COREDECK_SINGBOX_LX_PATH")).trimmed();
        if (!lxOverride.isEmpty() && QFileInfo(lxOverride).isFile()) return QFileInfo(lxOverride).absoluteFilePath();
        const QString configuredLx = QSettings().value(QStringLiteral("cores/singBoxLxPath")).toString().trimmed();
        if (!configuredLx.isEmpty() && QFileInfo(configuredLx).isFile())
            return QFileInfo(configuredLx).absoluteFilePath();
        if (!applicationDirectory.isEmpty()) {
            const QStringList lxCandidates{
                QDir(applicationDirectory).filePath(QStringLiteral("cores/sing-box-lx/") + executableName()),
                QDir(applicationDirectory).filePath(QStringLiteral("../cores/sing-box-lx/") + executableName()),
                QDir(applicationDirectory).filePath(QStringLiteral("../../cores/sing-box-lx/") + executableName())
            };
            for (const QString& candidate : lxCandidates)
                if (QFileInfo(candidate).isFile()) return QFileInfo(candidate).absoluteFilePath();
        }
    }
    const QString overridePath=QProcessEnvironment::systemEnvironment().value(QStringLiteral("COREDECK_SINGBOX_PATH")).trimmed();
    if(!overridePath.isEmpty()&&QFileInfo(overridePath).isFile()) return QFileInfo(overridePath).absoluteFilePath();
    const QString configured=QSettings().value(QStringLiteral("cores/singBoxPath")).toString().trimmed();
    if(!configured.isEmpty()&&QFileInfo(configured).isFile()) return QFileInfo(configured).absoluteFilePath();
    if(!applicationDirectory.isEmpty()) {
        const QStringList candidates{
            QDir(applicationDirectory).filePath(QStringLiteral("cores/")+executableName()),
            QDir(applicationDirectory).filePath(QStringLiteral("../cores/")+executableName())
        };
        for(const auto& path:candidates) if(QFileInfo(path).isFile()) return QFileInfo(path).absoluteFilePath();
    }
    return QStandardPaths::findExecutable(executableName());
}
} // namespace coredeck
