#include "runtime/rotating_log.h"
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace coredeck;

class RotatingLogTests final : public QObject {
    Q_OBJECT
private slots:
    void rotatesBeforeExceedingConfiguredLimit() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("instance/core.log"));
        QString error;
        QVERIFY2(RotatingLog::append(path, QStringLiteral("one\n"), 8, 2, &error), qPrintable(error));
        QVERIFY2(RotatingLog::append(path, QStringLiteral("two\n"), 8, 2, &error), qPrintable(error));
        QVERIFY2(RotatingLog::append(path, QStringLiteral("three\n"), 8, 2, &error), qPrintable(error));
        QFile active(path), rotated(path + QStringLiteral(".1"));
        QVERIFY(active.open(QIODevice::ReadOnly));
        QVERIFY(rotated.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(active.readAll()), QStringLiteral("three\n"));
        QCOMPARE(QString::fromUtf8(rotated.readAll()), QStringLiteral("one\ntwo\n"));
    }

    void rejectsInvalidLimits() {
        QString error;
        QVERIFY(!RotatingLog::append(QStringLiteral("log"), QStringLiteral("x"), 0, 1, &error));
        QVERIFY(!error.isEmpty());
    }
};

QTEST_GUILESS_MAIN(RotatingLogTests)
#include "test_rotating_log.moc"
