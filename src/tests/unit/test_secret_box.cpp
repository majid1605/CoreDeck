#include "infrastructure/secret_box.h"

#include <QTest>

using namespace coredeck;

class SecretBoxTests final : public QObject {
    Q_OBJECT
private slots:
    void roundTripsPlaintext()
    {
        const SecretBox box(QByteArray(32, 'k'));
        QString error = QStringLiteral("unchanged");
        const QString value = QStringLiteral(R"({"password":"pässword 🔐"})");
        const QString sealed = box.seal(value, &error);
        QVERIFY2(error == QStringLiteral("unchanged"), qPrintable(error));
        QVERIFY(SecretBox::looksEncrypted(sealed));
        QString openError = QStringLiteral("unchanged");
        QCOMPARE(box.open(sealed, &openError), value);
        QCOMPARE(openError, QStringLiteral("unchanged"));
    }

    void usesARandomNoncePerSeal()
    {
        const SecretBox box(QByteArray(32, 'k'));
        const QString first = box.seal(QStringLiteral("same"));
        const QString second = box.seal(QStringLiteral("same"));
        QVERIFY(!first.isEmpty());
        QVERIFY(!second.isEmpty());
        QVERIFY(first != second);
    }

    void detectsCiphertextCorruption()
    {
        const SecretBox box(QByteArray(32, 'k'));
        QString sealed = box.seal(QStringLiteral("secret"));
        QVERIFY(SecretBox::looksEncrypted(sealed));
        sealed[sealed.size() - 3] = sealed.at(sealed.size() - 3) == QLatin1Char('A')
            ? QLatin1Char('B') : QLatin1Char('A');
        QString openError;
        const QString opened = box.open(sealed, &openError);
        QVERIFY2(!openError.isEmpty(), "Tampered ciphertext must fail authentication.");
        QVERIFY2(opened.isEmpty(), "Tampered ciphertext must never produce plaintext.");
    }

    void rejectsAWrongKey()
    {
        const SecretBox writer(QByteArray(32, 'k'));
        const SecretBox reader(QByteArray(32, 'x'));
        const QString sealed = writer.seal(QStringLiteral("secret"));
        QString openError;
        const QString opened = reader.open(sealed, &openError);
        QVERIFY2(!openError.isEmpty(), "A wrong key must fail authentication.");
        QVERIFY2(opened.isEmpty(), "A wrong key must never produce plaintext.");
    }

    void passesLegacyPlaintextThrough()
    {
        const SecretBox box(QByteArray(32, 'k'));
        const QString legacy = QStringLiteral(R"({"password":"legacy"})");
        QString error = QStringLiteral("unchanged");
        QCOMPARE(box.open(legacy, &error), legacy);
        QCOMPARE(error, QStringLiteral("unchanged"));
    }

    void classifiesEncryptedAndLegacyValues()
    {
        QVERIFY(SecretBox::looksEncrypted(QStringLiteral("enc:v1:AA==:AA==")));
        QVERIFY(SecretBox::looksEncrypted(QStringLiteral("enc:v2:future-format")));
        QVERIFY(SecretBox::looksEncrypted(QStringLiteral(" ENC:V1:AA==:AA== ")));
        QVERIFY(!SecretBox::looksEncrypted(QStringLiteral("{}")));
        QVERIFY(!SecretBox::looksEncrypted(QString()));
    }

    void rejectsUnknownEnvelopeVersions()
    {
        const SecretBox box(QByteArray(32, 'k'));
        for (const QString& envelope : {
                 QStringLiteral("enc:v2:future-format"),
                 QStringLiteral("ENC:V1:AA==:AA=="),
                 QStringLiteral(" enc:v1:AA==:AA== ")}) {
            QString error;
            const QString opened = box.open(envelope, &error);
            QVERIFY(opened.isEmpty());
            QVERIFY2(!error.isEmpty(), "Unknown or damaged encrypted envelope prefixes must fail closed.");
        }
    }

    void handlesEmptySettings()
    {
        const SecretBox box(QByteArray(32, 'k'));
        QString error;
        QCOMPARE(box.seal(QString(), &error), QStringLiteral("{}"));
        QCOMPARE(box.open(QStringLiteral("{}"), &error), QStringLiteral("{}"));
    }

    void refusesAnInvalidKey()
    {
        const SecretBox box(QByteArray(31, 'k'));
        QVERIFY(!box.valid());
        QString sealError;
        QVERIFY(box.seal(QStringLiteral("secret"), &sealError).isEmpty());
        QVERIFY(!sealError.isEmpty());
        QString openError;
        QVERIFY(box.open(QStringLiteral("enc:v1:AA==:AA=="), &openError).isEmpty());
        QVERIFY(!openError.isEmpty());
    }
};

QTEST_GUILESS_MAIN(SecretBoxTests)
#include "test_secret_box.moc"
