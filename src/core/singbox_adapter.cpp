#include "core/singbox_adapter.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QSettings>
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
    const auto outbounds=root.value(QStringLiteral("outbounds"));
    if(!inbounds.isArray()||inbounds.toArray().isEmpty())
        return {false,QStringLiteral("sing-box configuration requires at least one inbound.")};
    if(!outbounds.isArray()||outbounds.toArray().isEmpty())
        return {false,QStringLiteral("sing-box configuration requires at least one outbound.")};
    bool proxyFound=false;
    for(const auto& item:outbounds.toArray()) {
        if(!item.isObject()) return {false,QStringLiteral("Every sing-box outbound must be an object.")};
        const auto outbound=item.toObject();
        if(outbound.value(QStringLiteral("tag")).toString()==QStringLiteral("proxy")) {
            proxyFound=true;
            if(outbound.value(QStringLiteral("type")).toString().isEmpty())
                return {false,QStringLiteral("The proxy outbound is missing its type.")};
        }
    }
    const auto route=root.value(QStringLiteral("route"));
    if(!route.isObject())return {false,QStringLiteral("sing-box configuration requires a route object.")};
    const QString finalTag=route.toObject().value(QStringLiteral("final")).toString();
    if(finalTag==QStringLiteral("proxy")&&proxyFound)return {true,{}};
    const auto endpoints=root.value(QStringLiteral("endpoints"));
    if(endpoints.isArray()){
        for(const auto& item:endpoints.toArray()){
            if(item.isObject()&&item.toObject().value(QStringLiteral("tag")).toString()==finalTag&&
               !item.toObject().value(QStringLiteral("type")).toString().isEmpty())return {true,{}};
        }
    }
    return {false,QStringLiteral("sing-box route.final must point to a configured proxy outbound or endpoint.")};
}
QString SingBoxAdapter::findExecutable(const QString& applicationDirectory) const {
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
