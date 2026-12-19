#include "core/singbox_adapter.h"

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
        qputenv("COREDECK_SINGBOX_LX_PATH", directory.filePath(QStringLiteral("missing-lx")));

        QVERIFY(SingBoxAdapter().findExecutable(directory.path()).isEmpty());
    }

    void upstreamRuntimeStillUsesItsOwnOverride()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        isolateSettings(directory.filePath(QStringLiteral("settings")));

        const QString upstream = createExecutable(directory.filePath(executableName()));
        QVERIFY(!upstream.isEmpty());
        qputenv("COREDECK_SINGBOX_PATH", upstream);

        QSettings settings;
        settings.setValue(QStringLiteral("cores/useSingBoxLx"), false);
        settings.sync();

        QCOMPARE(SingBoxAdapter().findExecutable(directory.path()), upstream);
    }
};

QTEST_GUILESS_MAIN(SingBoxAdapterTests)
#include "test_singbox_adapter.moc"
