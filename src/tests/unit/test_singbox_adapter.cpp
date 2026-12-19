#include "core/singbox_adapter.h"
#include "core/singbox_runtime_info.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using namespace coredeck;

class SingBoxAdapterTests final : public QObject {
    Q_OBJECT

private:
    static QString executableName()
    {
#ifdef Q_OS_WIN
        return QStringLiteral("sing-box.exe");
#else
        return QStringLiteral("sing-box");
#endif
    }

    static QString createExecutable(const QString& path)
    {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            return {};
        file.write("test executable");
        file.close();
#ifndef Q_OS_WIN
        QFile::setPermissions(path, QFile::permissions(path) |
            QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther);
#endif
        return QFileInfo(path).absoluteFilePath();
    }

    static void isolateSettings(const QString& directory)
    {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory);
        QCoreApplication::setOrganizationName(QStringLiteral("CoreDeckTests"));
        QCoreApplication::setApplicationName(QStringLiteral("SingBoxAdapterTests"));
        QSettings settings;
        settings.clear();
        settings.sync();
        qunsetenv("COREDECK_SINGBOX_PATH");
        qunsetenv("COREDECK_SINGBOX_LX_PATH");
    }

private slots:
    void selectedLxNeverFallsBackToUpstreamWhenMissing()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        isolateSettings(directory.filePath(QStringLiteral("settings")));

        const QString upstream = createExecutable(directory.filePath(executableName()));
        QVERIFY(!upstream.isEmpty());
        QSettings settings;
        settings.setValue(QStringLiteral("cores/singBoxPath"), upstream);
        settings.setValue(QStringLiteral("cores/useSingBoxLx"), true);
        settings.sync();

        QVERIFY2(SingBoxAdapter().findExecutable(directory.path()).isEmpty(),
                 "Selecting sing-box-lx must not silently return upstream sing-box.");
    }

    void selectedLxUsesOnlyItsDedicatedPortableDirectory()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        isolateSettings(directory.filePath(QStringLiteral("settings")));

        const QString upstream = createExecutable(directory.filePath(executableName()));
        const QString lxDirectory = QDir(directory.path()).filePath(
            QStringLiteral("cores/sing-box-lx"));
        QVERIFY(QDir().mkpath(lxDirectory));
        const QString lx = createExecutable(QDir(lxDirectory).filePath(executableName()));
        QVERIFY(!upstream.isEmpty());
        QVERIFY(!lx.isEmpty());

        QSettings settings;
        settings.setValue(QStringLiteral("cores/singBoxPath"), upstream);
        settings.setValue(QStringLiteral("cores/useSingBoxLx"), true);
        settings.sync();

        QCOMPARE(SingBoxAdapter().findExecutable(directory.path()), lx);
    }

    void invalidSelectedLxOverrideFailsClosed()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        isolateSettings(directory.filePath(QStringLiteral("settings")));

        const QString upstream = createExecutable(directory.filePath(executableName()));
        QVERIFY(!upstream.isEmpty());
        QSettings settings;
        settings.setValue(QStringLiteral("cores/singBoxPath"), upstream);
        settings.setValue(QStringLiteral("cores/useSingBoxLx"), true);
        settings.sync();
        qputenv("COREDECK_SINGBOX_LX_PATH", QFile::encodeName(directory.filePath(QStringLiteral("missing-lx"))));

        QVERIFY(SingBoxAdapter().findExecutable(directory.path()).isEmpty());
    }

    void parsesPinnedLxVersionAndBuildTags()
    {
        const QString output = QStringLiteral(
            "sing-box version 1.14.9-lx.56\n\n"
            "Environment: go1.26.0 linux/amd64\n"
            "Tags: with_gvisor,with_quic,with_wireguard,with_utls,with_xhttp,with_awg,with_trusttunnel,with_clash_api\n");
        const auto info = SingBoxRuntimeInfo::fromVersionOutput(output);
        QVERIFY2(info.valid, qPrintable(info.error));
        QVERIFY(info.singBoxLx);
        QVERIFY(info.supportsFeature(QStringLiteral("xhttp")));
        QVERIFY(info.supportsFeature(QStringLiteral("amneziawg")));
        QVERIFY(info.supportsFeature(QStringLiteral("trusttunnel")));
        QVERIFY(!info.supportsFeature(QStringLiteral("unknown")));
    }

    void rejectsLxVersionWithMissingRequiredBuildTags()
    {
        const QString output = QStringLiteral(
            "sing-box version 1.14.9-lx.56\n"
            "Tags: with_quic,with_wireguard,with_utls\n");
        const auto info = SingBoxRuntimeInfo::fromVersionOutput(output);
        QVERIFY(!info.valid);
        QVERIFY(!info.singBoxLx);
        QVERIFY(info.error.contains(QStringLiteral("with_awg")));
        QVERIFY(info.error.contains(QStringLiteral("with_xhttp")));
    }

    void recognizesUpstreamWithoutForkCapabilities()
    {
        const QString output = QStringLiteral(
            "sing-box version 1.14.9\n"
            "Tags: with_quic,with_wireguard,with_utls\n");
        const auto info = SingBoxRuntimeInfo::fromVersionOutput(output);
        QVERIFY(info.valid);
        QVERIFY(!info.singBoxLx);
        QVERIFY(!info.supportsFeature(QStringLiteral("xhttp")));
        QVERIFY(!info.supportsFeature(QStringLiteral("amneziawg")));
    }

    void upstreamRuntimeStillUsesItsOwnOverride()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        isolateSettings(directory.filePath(QStringLiteral("settings")));

        const QString upstream = createExecutable(directory.filePath(executableName()));
        QVERIFY(!upstream.isEmpty());
        qputenv("COREDECK_SINGBOX_PATH", QFile::encodeName(upstream));

        QSettings settings;
        settings.setValue(QStringLiteral("cores/useSingBoxLx"), false);
        settings.sync();

        QCOMPARE(SingBoxAdapter().findExecutable(directory.path()), upstream);
    }
};

QTEST_GUILESS_MAIN(SingBoxAdapterTests)
#include "test_singbox_adapter.moc"
