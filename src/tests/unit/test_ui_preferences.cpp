#include "application/ui_preferences.h"

#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using namespace coredeck;

class UiPreferencesTests final : public QObject {
    Q_OBJECT

private slots:
    void loadsDefaultsAndClampsInvalidEnums()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QSettings settings(directory.filePath(QStringLiteral("preferences.ini")), QSettings::IniFormat);

        const UiPreferences defaults = UiPreferences::load(settings);
        QCOMPARE(defaults.themeMode, 0);
        QVERIFY(defaults.toolbarVisible);
        QVERIFY(!defaults.followSystem);
        QCOMPARE(defaults.toolbarStyle, 0);
        QVERIFY(defaults.activeProfileId.isEmpty());
        QVERIFY(defaults.focusedInstanceId.isEmpty());

        settings.setValue(QStringLiteral("ui/themeMode"), 99);
        settings.setValue(QStringLiteral("ui/toolbarStyle"), -5);
        const UiPreferences clamped = UiPreferences::load(settings);
        QCOMPARE(clamped.themeMode, 2);
        QCOMPARE(clamped.toolbarStyle, 0);
        settings.setValue(QStringLiteral("appearance/followSystem"), true);
        // Legacy keys are migrated once. After schema version 2 is recorded,
        // changing an obsolete key must not override the current preference.
        QVERIFY(!UiPreferences::load(settings).followSystem);
    }

    void migratesLegacyKeysAndRecordsSchemaVersion()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QSettings settings(directory.filePath(QStringLiteral("legacy-preferences.ini")), QSettings::IniFormat);
        settings.setValue(QStringLiteral("themeMode"), 2);
        settings.setValue(QStringLiteral("toolbarVisible"), false);
        settings.setValue(QStringLiteral("toolbarStyle"), 3);
        settings.setValue(QStringLiteral("appearance/followSystem"), true);

        const UiPreferences migrated = UiPreferences::load(settings);
        QCOMPARE(migrated.themeMode, 2);
        QVERIFY(!migrated.toolbarVisible);
        QCOMPARE(migrated.toolbarStyle, 3);
        QVERIFY(migrated.followSystem);
        QCOMPARE(settings.value(QStringLiteral("ui/settingsVersion")).toInt(), 2);
        QVERIFY(settings.contains(QStringLiteral("ui/themeMode")));
        QVERIFY(settings.contains(QStringLiteral("ui/toolbarVisible")));
        QVERIFY(settings.contains(QStringLiteral("ui/toolbarStyle")));
        QVERIFY(settings.contains(QStringLiteral("followSystem")));
    }

    void persistsAllUiPreferences()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("preferences.ini"));
        {
            QSettings settings(path, QSettings::IniFormat);
            UiPreferences preferences;
            preferences.themeMode = 2;
            preferences.toolbarVisible = false;
            preferences.followSystem = true;
            preferences.toolbarStyle = 3;
            preferences.activeProfileId = QStringLiteral("profile-id");
            preferences.focusedInstanceId = QStringLiteral("instance-id");
            preferences.save(settings);
        }
        {
            QSettings settings(path, QSettings::IniFormat);
            const UiPreferences restored = UiPreferences::load(settings);
            QCOMPARE(restored.themeMode, 2);
            QVERIFY(!restored.toolbarVisible);
            QVERIFY(restored.followSystem);
            QCOMPARE(restored.toolbarStyle, 3);
            QCOMPARE(restored.activeProfileId, QStringLiteral("profile-id"));
            QCOMPARE(restored.focusedInstanceId, QStringLiteral("instance-id"));
        }
    }
};

QTEST_GUILESS_MAIN(UiPreferencesTests)
#include "test_ui_preferences.moc"
