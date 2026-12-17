#include "core/tor_config_builder.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QJsonArray>
#include <algorithm>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QStandardPaths>
#include <QHash>
#include <QSet>

namespace coredeck {
namespace {

QString torPath(const QString& path) {
    QString value = QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath());
    value.replace(QStringLiteral("\\"), QStringLiteral("/"));
    value.replace(QStringLiteral("\""), QStringLiteral("\\\""));
    return QStringLiteral("\"") + value + QStringLiteral("\"");
}

bool safeDirectiveValue(const QString& value) {
    return !value.contains(QLatin1Char('\n')) && !value.contains(QLatin1Char('\r'))
        && !value.contains(QChar::Null);
}

bool hasWhitespace(const QString& value) {
    return std::any_of(value.cbegin(), value.cend(), [](QChar c) { return c.isSpace(); });
}

QString makeTransportExecToken(const QString& executable, QString* error) {
    const QFileInfo sourceInfo(executable);
    if (!sourceInfo.isFile() || !sourceInfo.isExecutable()) {
        if (error) *error = QStringLiteral("Transport executable does not exist or is not executable: %1").arg(executable);
        return {};
    }
    const QString source = sourceInfo.canonicalFilePath().isEmpty()
        ? sourceInfo.absoluteFilePath() : sourceInfo.canonicalFilePath();
    if (!hasWhitespace(source)) return source;

    QStringList candidates;
#ifdef Q_OS_WIN
    candidates << qEnvironmentVariable("PUBLIC") << qEnvironmentVariable("ProgramData")
               << QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
               << QDir::tempPath();
#else
    candidates << QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
               << qEnvironmentVariable("XDG_CACHE_HOME")
               << QDir::homePath() + QStringLiteral("/.cache")
               << QDir::tempPath() << QStringLiteral("/tmp") << QStringLiteral("/var/tmp");
#endif
    const QByteArray hash = QCryptographicHash::hash(source.toUtf8(), QCryptographicHash::Sha256).toHex().left(12);
    QString name = sourceInfo.fileName();
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    if (dot > 0) name.insert(dot, QLatin1Char('-') + QString::fromLatin1(hash));
    else name += QLatin1Char('-') + QString::fromLatin1(hash);

    for (QString base : candidates) {
        base = QDir::cleanPath(base.trimmed());
        if (base.isEmpty() || hasWhitespace(base)) continue;
        const QString directory = QDir(base).filePath(QStringLiteral("coredeck-pt/%1").arg(QString::fromLatin1(hash)));
        if (hasWhitespace(directory) || !QDir().mkpath(directory)) continue;
#ifndef Q_OS_WIN
        QFile::setPermissions(QFileInfo(directory).absolutePath(),
            QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QFile::setPermissions(directory,
            QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
#endif
        const QString destination = QDir(directory).filePath(name);
        if (hasWhitespace(destination)) continue;
#ifndef Q_OS_WIN
        const QFileInfo existing(destination);
        if (existing.isSymLink() && existing.symLinkTarget() == source) return destination;
        if (QFileInfo::exists(destination) && !QFile::remove(destination)) continue;
        if (QFile::link(source, destination)) return destination;
#endif
        const QFileInfo cached(destination);
        if (cached.exists() && cached.size() == sourceInfo.size()
            && cached.lastModified() == sourceInfo.lastModified()) return destination;
        if (QFileInfo::exists(destination) && !QFile::remove(destination)) continue;
        if (!QFile::copy(source, destination)) continue;
#ifndef Q_OS_WIN
        QFile::setPermissions(destination, sourceInfo.permissions()
            | QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther);
#endif
        if (QFileInfo(destination).isExecutable()) return destination;
    }
    if (error) *error = QStringLiteral("Tor requires a whitespace-free ClientTransportPlugin exec path; CoreDeck could not create one for %1.").arg(source);
    return {};
}

} // namespace

QString TorConfigBuilder::transportExecutablePathToken(const QString& executable, QString* error) {
    if (error) error->clear();
    return makeTransportExecToken(executable, error);
}

QStringList TorConfigBuilder::bridgeLines(const QString& optionsJson, QString* error) {
    if (error) error->clear();
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(
        optionsJson.trimmed().isEmpty() ? QByteArrayLiteral("{}") : optionsJson.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) *error = QStringLiteral("Tor options must be a JSON object.");
        return {};
    }

    const QJsonValue value = document.object().value(QStringLiteral("bridges"));
    if (value.isUndefined()) return {};
    if (!value.isArray()) {
        if (error) *error = QStringLiteral("Tor bridges must be stored as an array of bridge lines.");
        return {};
    }

    QStringList lines;
    for (const QJsonValue& item : value.toArray()) {
        if (!item.isString()) {
            if (error) *error = QStringLiteral("A Tor bridge entry is not text.");
            return {};
        }
        QString line = item.toString().trimmed();
        if (line.isEmpty()) continue;
        if (!safeDirectiveValue(line) || line.contains(QLatin1Char('"'))) {
            if (error) *error = QStringLiteral("A Tor bridge entry contains an unsafe line break or quote.");
            return {};
        }
        if (line.startsWith(QStringLiteral("Bridge "), Qt::CaseInsensitive))
            line = line.mid(7).trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) continue;
        lines.append(line);
    }
    return lines;
}

TorConfigBuildResult TorConfigBuilder::build(
    const Instance& instance, const QString& dataDirectory, const QString& controlPortFile) const {
    if (instance.coreType != CoreType::Tor)
        return {false, {}, QStringLiteral("Tor configuration can only be built for a Tor Instance.")};
    if (instance.socksPort == 0 || instance.httpPort == 0)
        return {false, {}, QStringLiteral("Tor SOCKS/HTTP ports are invalid.")};
    if (dataDirectory.trimmed().isEmpty() || controlPortFile.trimmed().isEmpty())
        return {false, {}, QStringLiteral("Tor data and control-port paths are required.")};

    QJsonParseError parseError;
    const QJsonDocument optionsDocument = QJsonDocument::fromJson(
        instance.optionsJson.trimmed().isEmpty() ? QByteArrayLiteral("{}") : instance.optionsJson.toUtf8(),
        &parseError);
    if (parseError.error != QJsonParseError::NoError || !optionsDocument.isObject())
        return {false, {}, QStringLiteral("Tor options JSON is invalid.")};

    QString bridgeError;
    const QStringList bridges = bridgeLines(instance.optionsJson, &bridgeError);
    if (!bridgeError.isEmpty()) return {false, {}, bridgeError};

    const QJsonObject options = optionsDocument.object();
    const QStringList transports = {QStringLiteral("obfs4"), QStringLiteral("snowflake"),
        QStringLiteral("webtunnel"), QStringLiteral("meek_lite"), QStringLiteral("conjure"),
        QStringLiteral("dnstt")};
    QStringList lines{
        QStringLiteral("ClientOnly 1"),
        QStringLiteral("DataDirectory %1").arg(torPath(dataDirectory)),
        QStringLiteral("SocksPort 127.0.0.1:%1 IsolateSOCKSAuth").arg(instance.socksPort),
        QStringLiteral("HTTPTunnelPort 127.0.0.1:%1").arg(instance.httpPort),
        QStringLiteral("ControlPort auto"),
        QStringLiteral("ControlPortWriteToFile %1").arg(torPath(controlPortFile)),
        QStringLiteral("CookieAuthentication 1"),
        QStringLiteral("SafeLogging 1"),
        QStringLiteral("AvoidDiskWrites 0"),
        QStringLiteral("Log notice stdout"),
        QStringLiteral("RunAsDaemon 0"),
        QStringLiteral("ClientUseIPv6 1")
    };

    const QJsonObject plugins = options.value(QStringLiteral("transportPlugins")).toObject();
    QHash<QString, QStringList> executableCandidates;
    // Lyrebird implements these protocols in one managed-transport process.
    // Tor must receive a single comma-separated directive for each shared executable.
    executableCandidates.insert(QStringLiteral("obfs4"), {QStringLiteral("lyrebird"), QStringLiteral("obfs4proxy")});
    // Current Tor Expert Bundles run Snowflake through Lyrebird, but declare
    // it as its own ClientTransportPlugin directive/process.
    executableCandidates.insert(QStringLiteral("snowflake"), {QStringLiteral("lyrebird")});
    executableCandidates.insert(QStringLiteral("webtunnel"), {QStringLiteral("lyrebird"), QStringLiteral("webtunnel-client")});
    executableCandidates.insert(QStringLiteral("meek_lite"), {QStringLiteral("lyrebird"), QStringLiteral("meek-client")});
    executableCandidates.insert(QStringLiteral("conjure"), {QStringLiteral("conjure-client")});
    executableCandidates.insert(QStringLiteral("dnstt"), {QStringLiteral("dnstt-client")});
    executableCandidates.insert(QStringLiteral("obfs3"), {QStringLiteral("obfs3proxy")});
    executableCandidates.insert(QStringLiteral("obfs2"), {QStringLiteral("obfs2proxy")});
    QStringList warnings;
    QSet<QString> requiredTransports;
    for (const QString& bridge : bridges) {
        QString transport = bridge.section(QLatin1Char(' '), 0, 0).toLower();
        if (transport == QStringLiteral("meek-azure")) transport = QStringLiteral("meek_lite");
        if (executableCandidates.contains(transport)) requiredTransports.insert(transport);
    }
    const bool transportSelectionConfigured = options.contains(QStringLiteral("enabledTransports"));
    QSet<QString> enabledTransports;
    for (const QJsonValue& item : options.value(QStringLiteral("enabledTransports")).toArray()) {
        if (item.isString()) enabledTransports.insert(item.toString());
    }
    QHash<QString, QStringList> sharedTransportGroups;
    const QSet<QString> sharedLyrebirdProtocols{
        QStringLiteral("obfs4"), QStringLiteral("webtunnel"), QStringLiteral("meek_lite")
    };
    for (const QString& transport : transports) {
        if (!requiredTransports.contains(transport)) continue;
        if (transportSelectionConfigured && !enabledTransports.contains(transport))
            return {false, {}, QStringLiteral("Bridge transport %1 is disabled in Core settings. Enable it in the Core manager first.").arg(transport), {}};

        QString executable = plugins.value(transport).toString().trimmed();
        if (executable.isEmpty() && (transport == QStringLiteral("obfs4")
            || transport == QStringLiteral("snowflake") || transport == QStringLiteral("webtunnel")
            || transport == QStringLiteral("meek_lite")))
            executable = plugins.value(QStringLiteral("lyrebird")).toString().trimmed();
        if (executable.isEmpty()) {
            for (const QString& candidate : executableCandidates.value(transport)) {
                executable = QStandardPaths::findExecutable(candidate);
                if (!executable.isEmpty()) break;
            }
        } else if (!QFileInfo::exists(executable) || !QFileInfo(executable).isExecutable()) {
            return {false, {}, QStringLiteral("Configured %1 transport executable does not exist or is not executable: %2")
                .arg(transport, executable), {}};
        }
        if (executable.isEmpty())
            return {false, {}, QStringLiteral("Bridge transport %1 requires its pluggable transport executable. Install it or set its path in Tor settings.").arg(transport), {}};
        if (!safeDirectiveValue(executable))
            return {false, {}, QStringLiteral("Transport executable path contains an invalid line break."), {}};
        QString tokenError;
        const QString executableToken = transportExecutablePathToken(executable, &tokenError);
        if (executableToken.isEmpty()) return {false, {}, tokenError, {}};

        if (sharedLyrebirdProtocols.contains(transport)) {
            sharedTransportGroups[executableToken].append(transport);
            continue;
        }
        QString directive = QStringLiteral("ClientTransportPlugin %1 exec %2").arg(transport, executableToken);
        if (transport == QStringLiteral("conjure"))
            directive += QStringLiteral(" -registerURL https://registration.refraction.network/api");
        lines.append(directive);
    }
    for (auto it = sharedTransportGroups.cbegin(); it != sharedTransportGroups.cend(); ++it) {
        if (!it.value().isEmpty())
            lines.append(QStringLiteral("ClientTransportPlugin %1 exec %2")
                .arg(it.value().join(QLatin1Char(',')), it.key()));
    }

    if (!bridges.isEmpty()) {
        lines.append(QStringLiteral("UseBridges 1"));
        for (const QString& bridge : bridges)
            lines.append(QStringLiteral("Bridge %1").arg(bridge));
    } else {
        lines.append(QStringLiteral("UseBridges 0"));
    }

    const QString exitNodes = options.value(QStringLiteral("exitNodes")).toString().trimmed();
    if (!exitNodes.isEmpty()) {
        if (!safeDirectiveValue(exitNodes))
            return {false, {}, QStringLiteral("Tor exit-node selection contains an invalid line break.")};
        lines.append(QStringLiteral("ExitNodes %1").arg(exitNodes));
    }
    if (options.value(QStringLiteral("strictNodes")).toBool())
        lines.append(QStringLiteral("StrictNodes 1"));

    return {true, lines.join(QLatin1Char('\n')) + QLatin1Char('\n'), {}, warnings};
}

} // namespace coredeck
