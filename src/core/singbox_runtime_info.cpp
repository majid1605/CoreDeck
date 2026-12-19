#include "core/singbox_runtime_info.h"

#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>

namespace coredeck {
namespace {

const QSet<QString>& requiredReleaseTags()
{
    static const QSet<QString> tags{
        QStringLiteral("with_quic"),
        QStringLiteral("with_wireguard"),
        QStringLiteral("with_utls"),
        QStringLiteral("with_xhttp"),
        QStringLiteral("with_awg"),
        QStringLiteral("with_trusttunnel"),
        QStringLiteral("with_clash_api")
    };
    return tags;
}

} // namespace

QString SingBoxRuntimeInfo::supportedSingBoxLxVersion()
{
    // This is the latest release reviewed against CoreDeck's generated schema
    // and the official LX desktop build-tag manifest at the time of pinning.
    return QStringLiteral("1.14.9-lx.56");
}

bool SingBoxRuntimeInfo::supportsFeature(const QString& feature) const
{
    if (!valid)
        return false;
    const QString normalized = feature.trimmed().toLower();
    if (normalized == QStringLiteral("xhttp"))
        return singBoxLx && buildTags.contains(QStringLiteral("with_xhttp"));
    if (normalized == QStringLiteral("amneziawg"))
        return singBoxLx && buildTags.contains(QStringLiteral("with_awg"));
    if (normalized == QStringLiteral("trusttunnel"))
        return singBoxLx && buildTags.contains(QStringLiteral("with_trusttunnel"));
    if (normalized == QStringLiteral("clash-api"))
        return buildTags.contains(QStringLiteral("with_clash_api"));
    if (normalized == QStringLiteral("masque") ||
        normalized == QStringLiteral("reality-hybrid-keyshare"))
        return singBoxLx;
    return false;
}

SingBoxRuntimeInfo SingBoxRuntimeInfo::fromVersionOutput(const QString& output)
{
    SingBoxRuntimeInfo info;
    static const QRegularExpression versionPattern(
        QStringLiteral("(?m)^sing-box version\\s+([^\\s]+)"));
    static const QRegularExpression tagsPattern(
        QStringLiteral("(?m)^Tags:\\s*(.*)$"));

    const auto versionMatch = versionPattern.match(output);
    if (!versionMatch.hasMatch()) {
        info.error = QStringLiteral("The executable did not identify itself as sing-box.");
        return info;
    }
    info.version = versionMatch.captured(1).trimmed();

    const auto tagsMatch = tagsPattern.match(output);
    if (tagsMatch.hasMatch()) {
        for (const QString& tag : tagsMatch.captured(1).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QString normalized = tag.trimmed();
            if (!normalized.isEmpty() && !info.buildTags.contains(normalized))
                info.buildTags.append(normalized);
        }
    }

    const QStringList missingTags = [&] {
        QStringList missing;
        for (const QString& tag : requiredReleaseTags())
            if (!info.buildTags.contains(tag))
                missing.append(tag);
        missing.sort();
        return missing;
    }();

    if (info.version == supportedSingBoxLxVersion() && missingTags.isEmpty()) {
        info.valid = true;
        info.singBoxLx = true;
        return info;
    }

    if (info.version.contains(QStringLiteral("-lx."), Qt::CaseInsensitive)) {
        info.error = QStringLiteral("Unsupported sing-box-lx build %1. CoreDeck requires %2 with its reviewed build tags; missing: %3.")
            .arg(info.version, supportedSingBoxLxVersion(),
                 missingTags.isEmpty() ? QStringLiteral("none") : missingTags.join(QStringLiteral(", ")));
        return info;
    }

    info.valid = true;
    info.singBoxLx = false;
    return info;
}

SingBoxRuntimeInfo SingBoxRuntimeInfo::probe(const QString& executablePath, int timeoutMilliseconds)
{
    SingBoxRuntimeInfo info;
    const QFileInfo executable(executablePath);
    if (!executable.exists() || !executable.isFile()) {
        info.error = QStringLiteral("sing-box executable does not exist: %1").arg(executablePath);
        return info;
    }
#ifndef Q_OS_WIN
    if (!executable.isExecutable()) {
        info.error = QStringLiteral("sing-box executable is not executable: %1").arg(executablePath);
        return info;
    }
#endif
    QProcess process;
    process.setProgram(executable.absoluteFilePath());
    process.setArguments({QStringLiteral("version")});
    process.setProcessChannelMode(QProcess::MergedChannels);
    if (!process.startDetached()) {
        // startDetached is not used for probing; this branch is intentionally
        // unreachable and kept out of the process lifecycle.
    }
    process.start(executable.absoluteFilePath(), {QStringLiteral("version")});
    if (!process.waitForStarted(3000)) {
        info.error = QStringLiteral("Cannot start sing-box version probe: %1").arg(process.errorString());
        return info;
    }
    if (!process.waitForFinished(qMax(1000, timeoutMilliseconds))) {
        process.kill();
        process.waitForFinished(1000);
        info.error = QStringLiteral("sing-box version probe timed out.");
        return info;
    }
    const QString output = QString::fromLocal8Bit(process.readAllStandardOutput() +
                                                    process.readAllStandardError()).trimmed();
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        info.error = QStringLiteral("sing-box version probe failed: %1").arg(output);
        return info;
    }
    return fromVersionOutput(output);
}

} // namespace coredeck
