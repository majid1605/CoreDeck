#include "core/core_validation_runner.h"

#include "core/core_validation_command.h"
#include "runtime/core_process.h"

#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QProcess>
#include <QSaveFile>
#include <QTemporaryDir>

namespace coredeck {
namespace {
constexpr int kStartTimeoutMs = 5000;
constexpr int kValidationTimeoutMs = 15000;
constexpr int kKillWaitMs = 2000;
constexpr qsizetype kMaxOutputBytes = 1024 * 1024;
}

CoreValidationResult CoreValidationRunner::validate(CoreType coreType, const QString& executablePath,
                                                     const QByteArray& config, const QString& workingDirectory)
{
    QTemporaryDir temporary;
    if (!temporary.isValid())
        return {false, -1, {}, QStringLiteral("Cannot create a private temporary directory for Core validation.")};

    const QString fileName = coreType == CoreType::Concord
        ? QStringLiteral("config.yaml") : QStringLiteral("config.json");
    const QString configPath = temporary.filePath(fileName);
    QSaveFile file(configPath);
    if (!file.open(QIODevice::WriteOnly) || file.write(config) != config.size() || !file.commit())
        return {false, -1, {}, QStringLiteral("Cannot write temporary Core validation config: %1").arg(file.errorString())};
    if (!QFile::setPermissions(configPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner))
        return {false, -1, {}, QStringLiteral("Cannot restrict temporary Core validation config permissions.")};

    return validateFile(coreType, executablePath, configPath,
                        workingDirectory.trimmed().isEmpty() ? temporary.path() : workingDirectory);
}

CoreValidationResult CoreValidationRunner::validateFile(CoreType coreType, const QString& executablePath,
                                                         const QString& configPath, const QString& workingDirectory)
{
    const QFileInfo executable(executablePath);
    if (!executable.isFile())
        return {false, -1, {}, QStringLiteral("Selected Core executable does not exist: %1").arg(executablePath)};
#ifndef Q_OS_WIN
    if (!executable.isExecutable())
        return {false, -1, {}, QStringLiteral("Selected Core file is not executable: %1").arg(executablePath)};
#endif
    if (!QFileInfo::isFile(configPath))
        return {false, -1, {}, QStringLiteral("Core validation config file does not exist: %1").arg(configPath)};

    const QStringList arguments = coreValidationArguments(coreType, configPath, workingDirectory);
    if (arguments.isEmpty())
        return {false, -1, {}, QStringLiteral("No native validation command is defined for this Core type.")};

    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.setWorkingDirectory(workingDirectory.trimmed().isEmpty()
        ? QFileInfo(configPath).absolutePath() : workingDirectory);
    process.setProcessEnvironment(CoreProcess::buildProcessEnvironment(executablePath));
    QByteArray output;
    bool outputExceeded = false;
    QObject::connect(&process, &QProcess::readyRead, &process, [&] {
        output += process.readAll();
        if (output.size() > kMaxOutputBytes) {
            outputExceeded = true;
            process.kill();
        }
    });
    process.start(executablePath, arguments);
    if (!process.waitForStarted(kStartTimeoutMs))
        return {false, -1, {}, QStringLiteral("Core validator could not start: %1").arg(process.errorString())};

    if (!process.waitForFinished(kValidationTimeoutMs)) {
        process.kill();
        process.waitForFinished(kKillWaitMs);
        return {false, -1, QString::fromUtf8(output).trimmed(),
                QStringLiteral("Core configuration validation timed out after 15 seconds.")};
    }
    output += process.readAll();
    if (outputExceeded)
        return {false, process.exitCode(), QString::fromUtf8(output.left(kMaxOutputBytes)).trimmed(),
                QStringLiteral("Core validator output exceeded the 1 MiB safety limit.")};
    const QString outputText = QString::fromUtf8(output).trimmed();
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        return {false, process.exitCode(), outputText,
                outputText.isEmpty()
                    ? QStringLiteral("Core validator exited with code %1.").arg(process.exitCode())
                    : outputText};
    return {true, process.exitCode(), outputText, {}};
}

} // namespace coredeck
