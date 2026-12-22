#include "core/subscription_fetch_policy.h"
#include <QtTest>

using namespace coredeck;

class SubscriptionFetchPolicyTests final : public QObject {
    Q_OBJECT
private slots:
    void acceptsPublicHttpAndHttpsUrls() {
        QVERIFY(validateSubscriptionUrl(QUrl(QStringLiteral("https://sub.example.com/path?token=abc"))).isEmpty());
        QVERIFY(validateSubscriptionUrl(QUrl(QStringLiteral("http://sub.example.com/list"))).isEmpty());
        QVERIFY(validateSubscriptionUrl(QUrl(QStringLiteral("https://203.0.113.10:8443/sub"))).isEmpty());
    }
    void allowsPrivateLanAddressesForSelfHostedPanels() {
        QVERIFY(validateSubscriptionUrl(QUrl(QStringLiteral("http://192.168.1.20:2096/sub"))).isEmpty());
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
            QVERIFY2(!validateSubscriptionUrl(QUrl(url)).isEmpty(), qPrintable(url));
    }
};

QTEST_APPLESS_MAIN(SubscriptionFetchPolicyTests)
#include "test_subscription_fetch_policy.moc"
