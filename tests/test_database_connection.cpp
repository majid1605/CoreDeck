#include "infrastructure/database_connection.h"
#include "infrastructure/instance_repository.h"
#include "infrastructure/profile_repository.h"
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>
using namespace coredeck;
class DatabaseConnectionTests final : public QObject {
 Q_OBJECT
private slots:
 void repositoriesShareOneConfiguredConnection() {
  QTemporaryDir directory; QVERIFY(directory.isValid());
  DatabaseConnection connection(directory.filePath(QStringLiteral("coredeck.sqlite")));
  QVERIFY2(connection.isOpen(), qPrintable(connection.lastError()));
  InstanceRepository instances(connection.database());
  ProfileRepository profiles(connection.database());
  QVERIFY2(instances.isOpen(), qPrintable(instances.lastError()));
  QVERIFY2(profiles.isOpen(), qPrintable(profiles.lastError()));
  Profile profile; profile.name = QStringLiteral("Shared database");
  QVERIFY2(profiles.saveProfile(profile), qPrintable(profiles.lastError()));
  Instance instance; instance.name = QStringLiteral("Shared connection instance");
  instance.profileId = profile.id;
  QVERIFY2(instances.save(instance), qPrintable(instances.lastError()));
  QSqlQuery query(connection.database());
  QVERIFY(query.exec(QStringLiteral("PRAGMA foreign_keys"))); QVERIFY(query.next());
  QCOMPARE(query.value(0).toInt(), 1);
  QVERIFY(query.exec(QStringLiteral("PRAGMA journal_mode"))); QVERIFY(query.next());
  QCOMPARE(query.value(0).toString().toLower(), QStringLiteral("wal"));
 }
};
QTEST_GUILESS_MAIN(DatabaseConnectionTests)
#include "test_database_connection.moc"
