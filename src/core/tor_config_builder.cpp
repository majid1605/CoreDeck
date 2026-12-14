#include "core/tor_config_builder.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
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

} // namespace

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
    // The Tor Expert Bundle ships Snowflake as a separate managed PT binary.
    // Lyrebird handles obfs4, meek_lite and WebTunnel; it is not Snowflake's
    // launcher. Keep the two process groups separate.
    executableCandidates.insert(QStringLiteral("snowflake"), {QStringLiteral("snowflake-client")});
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
        // Only register PTs referenced by an actual Bridge line. Registering
        // every enabled transport launches unrelated helpers that may not be
        // installed in the imported bundle.
        if (!requiredTransports.contains(transport)) continue;
        if (transportSelectionConfigured && !enabledTransports.contains(transport))
            return {false, {}, QStringLiteral("Bridge transport %1 is disabled in Core settings. Enable it in the Core manager first.").arg(transport), {}};

        QString executable = plugins.value(transport).toString().trimmed();
        if (transport == QStringLiteral("snowflake") && !executable.isEmpty()) {
            const QString lyrebird = plugins.value(QStringLiteral("lyrebird")).toString().trimmed();
            if (!lyrebird.isEmpty()
                && QFileInfo(executable).canonicalFilePath() == QFileInfo(lyrebird).canonicalFilePath())
                executable.clear(); // Discard the legacy Lyrebird-as-Snowflake mapping.
        }
        if (executable.isEmpty() && (transport == QStringLiteral("obfs4")
            || transport == QStringLiteral("webtunnel") || transport == QStringLiteral("meek_lite")))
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
        if (executable.isEmpty()) {
            if (requiredTransports.contains(transport))
                return {false, {}, QStringLiteral("Bridge transport %1 requires its pluggable transport executable. Install it or set its path in Tor settings.")
                    .arg(transport), {}};
            continue;
        }
        if (!safeDirectiveValue(executable))
            return {false, {}, QStringLiteral("Transport executable path contains an invalid line break."), {}};
        if (sharedLyrebirdProtocols.contains(transport)) {
            const QFileInfo executableInfo(executable);
            QString groupKey = executableInfo.canonicalFilePath();
            if (groupKey.isEmpty()) groupKey = executableInfo.absoluteFilePath();
            sharedTransportGroups[groupKey].append(transport);
            continue;
        }

        QString directive = QStringLiteral("ClientTransportPlugin %1 exec %2")
            .arg(transport, torPath(executable));
        if (transport == QStringLiteral("conjure"))
            directive += QStringLiteral(" -registerURL https://registration.refraction.network/api");
        lines.append(directive);
    }
    for (auto it = sharedTransportGroups.cbegin(); it != sharedTransportGroups.cend(); ++it) {
        if (it.value().isEmpty()) continue;
        lines.append(QStringLiteral("ClientTransportPlugin %1 exec %2")
            .arg(it.value().join(QLatin1Char(',')), torPath(it.key())));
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
