#include "core/external_core_adapter.h"

#include "core/xray_adapter.h"

#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <utility>

namespace coredeck {

ExternalCoreAdapter::ExternalCoreAdapter(QString executablePath, QStringList runArguments,
                                         QStringList validationArguments)
    : executablePath_(std::move(executablePath)),
      runArguments_(std::move(runArguments)),
      validationArguments_(std::move(validationArguments)) {
    QSettings settings;
    if (executablePath_.trimmed().isEmpty()) {
        executablePath_ = QProcessEnvironment::systemEnvironment()
            .value(QStringLiteral("COREDECK_EXTERNAL_CORE_PATH")).trimmed();
        if (executablePath_.isEmpty())
            executablePath_ = settings.value(QStringLiteral("cores/externalPath")).toString().trimmed();
    }
    if (runArguments_.isEmpty()) {
        runArguments_ = settings.value(QStringLiteral("cores/externalRunArguments")).toStringList();
        if (runArguments_.isEmpty())
            runArguments_ = QProcess::splitCommand(
                settings.value(QStringLiteral("cores/externalRunArguments"),
                               QStringLiteral("run -c \"{config}\"")).toString());
    }
    if (validationArguments_.isEmpty()) {
        validationArguments_ = settings.value(QStringLiteral("cores/externalValidationArguments")).toStringList();
        if (validationArguments_.isEmpty())
            validationArguments_ = QProcess::splitCommand(
                settings.value(QStringLiteral("cores/externalValidationArguments"),
                               QStringLiteral("run -test -config \"{config}\"")).toString());
    }
}

CoreType ExternalCoreAdapter::type() const noexcept { return CoreType::External; }
QString ExternalCoreAdapter::displayName() const { return QStringLiteral("External (Xray-compatible)"); }
QString ExternalCoreAdapter::executableName() const { return QFileInfo(executablePath_).fileName(); }

QStringList ExternalCoreAdapter::expandTemplate(const QStringList& arguments, const QString& configPath) {
    QStringList expanded;
    expanded.reserve(arguments.size());
    for (QString argument : arguments) {
        argument.replace(QStringLiteral("{config}"), configPath);
        expanded.append(std::move(argument));
    }
    return expanded;
}

QStringList ExternalCoreAdapter::argumentsForConfig(const QString& configPath) const {
    if (configPath.trimmed().isEmpty() ||
        !std::any_of(runArguments_.cbegin(), runArguments_.cend(),
                     [](const QString& value) { return value.contains(QStringLiteral("{config}")); }))
        return {};
    return expandTemplate(runArguments_, configPath);
}

QStringList ExternalCoreAdapter::validationArgumentsForConfig(const QString& configPath) const {
    if (configPath.trimmed().isEmpty() ||
        !std::any_of(validationArguments_.cbegin(), validationArguments_.cend(),
                     [](const QString& value) { return value.contains(QStringLiteral("{config}")); }))
        return {};
    return expandTemplate(validationArguments_, configPath);
}

ConfigValidationResult ExternalCoreAdapter::validateConfig(const QByteArray& json) const {
    // External adapters currently use the documented Xray JSON compatibility contract.
    return XrayAdapter().validateConfig(json);
}

QString ExternalCoreAdapter::findExecutable() const {
    if (executablePath_.trimmed().isEmpty()) return {};
    const QFileInfo info(executablePath_);
    if (info.exists() && info.isFile() && info.isExecutable())
        return info.absoluteFilePath();
    return QStandardPaths::findExecutable(executablePath_);
}

bool ExternalCoreAdapter::isConfigured() const {
    return !findExecutable().isEmpty() &&
           !runArguments_.isEmpty() &&
           !validationArguments_.isEmpty() &&
           std::any_of(runArguments_.cbegin(), runArguments_.cend(),
                       [](const QString& value) { return value.contains(QStringLiteral("{config}")); }) &&
           std::any_of(validationArguments_.cbegin(), validationArguments_.cend(),
                       [](const QString& value) { return value.contains(QStringLiteral("{config}")); });
}

} // namespace coredeck
