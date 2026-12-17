#include "../../ui/filereader.h"

#include <QCoreApplication>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

class FileReaderTests final : public QObject
{
    Q_OBJECT

private slots:
    void migratesLegacySettingsAndNormalizesInvalidValues()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        const QString oldOrganization = QCoreApplication::organizationName();
        const QString oldApplication = QCoreApplication::applicationName();
        const QSettings::Format oldFormat = QSettings::defaultFormat();
        const QString oldUserPath = QSettings::path(QSettings::IniFormat, QSettings::UserScope);

        QCoreApplication::setOrganizationName(QStringLiteral("CoreDeckFileReaderTests"));
        QCoreApplication::setApplicationName(QStringLiteral("Migration"));
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
        QSettings::setDefaultFormat(QSettings::IniFormat);

        {
            QSettings legacy;
            legacy.setValue(QStringLiteral("tcpParallel"), 0);
            legacy.setValue(QStringLiteral("tcpTimeoutMs"), 999999);
            legacy.setValue(QStringLiteral("ipCheckMinutes"), -1);
            legacy.setValue(QStringLiteral("defaultDns"), QString());
            legacy.setValue(QStringLiteral("apiUrl"), QStringLiteral("not-a-url"));
            legacy.setValue(QStringLiteral("toolbarStyle"), QStringLiteral("unknown"));
            legacy.sync();

            FileReader reader;
            QSettings migrated;
            QCOMPARE(migrated.value(QStringLiteral("deck/settingsVersion")).toInt(), 2);
            QCOMPARE(reader.value(QStringLiteral("tcpParallel"), QStringLiteral("64")), QStringLiteral("64"));
            QCOMPARE(reader.value(QStringLiteral("tcpTimeoutMs"), QStringLiteral("3000")), QStringLiteral("3000"));
            QCOMPARE(reader.value(QStringLiteral("ipCheckMinutes"), QStringLiteral("5")), QStringLiteral("5"));
            QCOMPARE(reader.value(QStringLiteral("defaultDns"), QString()).trimmed(),
                     QStringLiteral("1.1.1.1, 8.8.8.8"));
            QCOMPARE(reader.value(QStringLiteral("apiUrl"), QString()),
                     QStringLiteral("https://ipinfo.io/json?token={key}"));
            QCOMPARE(reader.value(QStringLiteral("toolbarStyle"), QString()),
                     QStringLiteral("iconAndText"));
            migrated.setValue(QStringLiteral("deck/settingsVersion"), 9);
            migrated.sync();
        }
        {
            FileReader futureReader;
            QSettings futureSettings;
            QCOMPARE(futureSettings.value(QStringLiteral("deck/settingsVersion")).toInt(), 9);
        }

        QSettings::setDefaultFormat(oldFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, oldUserPath);
        QCoreApplication::setOrganizationName(oldOrganization);
        QCoreApplication::setApplicationName(oldApplication);
    }
};

QTEST_MAIN(FileReaderTests)
#include "test_file_reader.moc"
