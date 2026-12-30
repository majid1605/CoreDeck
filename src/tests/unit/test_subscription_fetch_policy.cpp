#include "core/subscription_fetch_policy.h"
#include <QtTest>

using namespace coredeck;

class SubscriptionFetchPolicyTests final : public QObject {
    Q_OBJECT
private slots:
    void acceptsPublicHttpsUrls() {
        QVERIFY(validateSubscriptionUrl(QUrl(QStringLiteral("https://sub.example.com/path?token=abc"))).isEmpty());
        QVERIFY(validateSubscriptionUrl(QUrl(QStringLiteral("https://203.0.113.10:8443/sub"))).isEmpty());
    }

    void rejectsInsecureHttpByDefault() {
        QVERIFY(!validateSubscriptionUrl(QUrl(QStringLiteral("http://sub.example.com/list"))).isEmpty());
        QVERIFY(validateSubscriptionUrl(QUrl(QStringLiteral("http://sub.example.com/list")), true).isEmpty());
    }

    void rejectsOtherSchemesAndMissingHosts() {
        QVERIFY(!validateSubscriptionUrl(QUrl(QStringLiteral("file:///etc/passwd"))).isEmpty());
        QVERIFY(!validateSubscriptionUrl(QUrl(QStringLiteral("ftp://example.com/sub"))).isEmpty());
        QVERIFY(!validateSubscriptionUrl(QUrl(QStringLiteral("https:///nohost"))).isEmpty());
        QVERIFY(!validateSubscriptionUrl(QUrl()).isEmpty());
    }

    void rejectsLoopbackLinkLocalAndLocalhost() {
        const QStringList blocked{
            QStringLiteral("http://127.0.0.1:10808/"),
            QStringLiteral("http://127.1.2.3/"),
            QStringLiteral("http://[::1]/"),
            QStringLiteral("http://localhost/sub"),
            QStringLiteral("http://api.localhost/sub"),
            QStringLiteral("http://169.254.169.254/latest/meta-data"),
            QStringLiteral("http://[fe80::1]/"),
            QStringLiteral("http://0.0.0.0/")};
        for (const QString& url : blocked)
            QVERIFY2(!validateSubscriptionUrl(QUrl(url), true).isEmpty(), qPrintable(url));
    }

    // Private and shared address space must remain blocked even when HTTP
    // has been explicitly enabled.
    void rejectsPrivateCarrierNatAndBroadcastRanges() {
        const QStringList blocked{
            QStringLiteral("https://192.168.1.20/sub"),
            QStringLiteral("https://10.0.0.5/sub"),
            QStringLiteral("https://172.16.4.9/sub"),
            QStringLiteral("https://172.31.255.1/sub"),
            QStringLiteral("https://100.64.0.1/sub"),
            QStringLiteral("https://100.127.255.254/sub"),
            QStringLiteral("https://224.0.0.1/sub"),
            QStringLiteral("https://255.255.255.255/sub"),
            QStringLiteral("https://[::ffff:192.168.1.20]/sub"),
            QStringLiteral("https://[fc00::1]/sub"),
            QStringLiteral("https://[fd12:3456::1]/sub"),
            QStringLiteral("https://[::]/sub")};
        for (const QString& url : blocked)
            QVERIFY2(!validateSubscriptionUrl(QUrl(url), true).isEmpty(), qPrintable(url));
    }

    void validatesRedirectTargetsAgainstTheSamePolicy() {
        const QUrl base(QStringLiteral("https://subscription.example/list"));
        QVERIFY(!validateSubscriptionRedirectTarget(base, QUrl(QStringLiteral("http://127.0.0.1:8080/")), true).isEmpty());
        QVERIFY(!validateSubscriptionRedirectTarget(base, QUrl(QStringLiteral("https://192.168.1.20/private"))).isEmpty());
        QVERIFY(!validateSubscriptionRedirectTarget(base, QUrl(QStringLiteral("https://[fc00::1]/private"))).isEmpty());
        QVERIFY(!validateSubscriptionRedirectTarget(base, QUrl(QStringLiteral("http://public.example/list"))).isEmpty());
        QVERIFY(validateSubscriptionRedirectTarget(base, QUrl(QStringLiteral("../next"))).isEmpty());
        QVERIFY(validateSubscriptionRedirectTarget(base, QUrl(QStringLiteral("http://public.example/list")), true).isEmpty());
        QVERIFY(!validateSubscriptionRedirectTarget(base, QUrl()).isEmpty());
    }

    void blocksPrivateAddressHelperDirectly() {
        QVERIFY(isBlockedSubscriptionAddress(QHostAddress(QStringLiteral("192.168.1.20"))));
        QVERIFY(isBlockedSubscriptionAddress(QHostAddress(QStringLiteral("10.10.10.10"))));
        QVERIFY(isBlockedSubscriptionAddress(QHostAddress(QStringLiteral("172.20.0.1"))));
        QVERIFY(isBlockedSubscriptionAddress(QHostAddress(QStringLiteral("100.100.1.1"))));
        QVERIFY(isBlockedSubscriptionAddress(QHostAddress(QStringLiteral("::ffff:10.0.0.1"))));
        QVERIFY(!isBlockedSubscriptionAddress(QHostAddress(QStringLiteral("203.0.113.10"))));
        QVERIFY(!isBlockedSubscriptionAddress(QHostAddress(QStringLiteral("8.8.8.8"))));
        QVERIFY(!isBlockedSubscriptionAddress(QHostAddress(QStringLiteral("2606:4700:4700::1111"))));
    }
};

QTEST_APPLESS_MAIN(SubscriptionFetchPolicyTests)
#include "test_subscription_fetch_policy.moc"
