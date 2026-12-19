#include "core/singbox_runtime_info.h"

#include <QtTest>

using namespace coredeck;

class SingBoxRuntimeInfoTests final : public QObject {
    Q_OBJECT

private slots:
    void acceptsOnlyPinnedLXBuildWithReviewedTags()
    {
        const QString output = QStringLiteral(
            "sing-box version 1.14.9-lx.56 (go1.26.0 linux/amd64, CGO enabled)\n"
            "Tags: with_gvisor,with_quic,with_wireguard,with_utls,with_xhttp,with_awg,with_trusttunnel,with_clash_api");
        const SingBoxRuntimeInfo info = SingBoxRuntimeInfo::fromVersionOutput(output);
        QVERIFY(info.valid);
        QVERIFY(info.singBoxLx);
        QCOMPARE(info.version, SingBoxRuntimeInfo::supportedSingBoxLxVersion());
        QVERIFY(info.supportsFeature(QStringLiteral("masque")));
        QVERIFY(info.supportsFeature(QStringLiteral("xhttp")));
        QVERIFY(info.supportsFeature(QStringLiteral("amneziawg")));
        QVERIFY(info.supportsFeature(QStringLiteral("reality-hybrid-keyshare")));
    }

    void rejectsPinnedLXBuildWithMissingRequiredTags()
    {
        const QString output = QStringLiteral(
            "sing-box version 1.14.9-lx.56\n"
            "Tags: with_quic,with_wireguard,with_utls,with_xhttp,with_awg,with_trusttunnel,with_clash_api");
        const SingBoxRuntimeInfo info = SingBoxRuntimeInfo::fromVersionOutput(output);
        QVERIFY(!info.valid);
        QVERIFY(!info.singBoxLx);
        QVERIFY(info.error.contains(QStringLiteral("with_gvisor")));
    }

    void doesNotAdvertiseForkFeaturesForUpstreamSingBox()
    {
        const SingBoxRuntimeInfo info = SingBoxRuntimeInfo::fromVersionOutput(
            QStringLiteral("sing-box version 1.14.9\nTags: with_quic,with_wireguard"));
        QVERIFY(info.valid);
        QVERIFY(!info.singBoxLx);
        QVERIFY(!info.supportsFeature(QStringLiteral("masque")));
        QVERIFY(!info.supportsFeature(QStringLiteral("xhttp")));
        QVERIFY(!info.supportsFeature(QStringLiteral("amneziawg")));
    }

    void rejectsUnknownLXReleaseEvenWhenAllTagsArePresent()
    {
        const SingBoxRuntimeInfo info = SingBoxRuntimeInfo::fromVersionOutput(
            QStringLiteral("sing-box version 1.14.9-lx.57\n"
                           "Tags: with_gvisor,with_quic,with_wireguard,with_utls,with_xhttp,with_awg,with_trusttunnel,with_clash_api"));
        QVERIFY(!info.valid);
        QVERIFY(info.error.contains(SingBoxRuntimeInfo::supportedSingBoxLxVersion()));
    }
};

QTEST_GUILESS_MAIN(SingBoxRuntimeInfoTests)
#include "test_singbox_runtime_info.moc"
