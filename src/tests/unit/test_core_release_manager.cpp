#include "core/core_release_manager.h"
#include "core/singbox_runtime_info.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

using namespace coredeck;

class CoreReleaseManagerTest final:public QObject{
    Q_OBJECT
private:
    static QByteArray metadata(const QString& tag,const QString& assetName,const QString& digest=QStringLiteral("sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"),bool draft=false,bool prerelease=false,qint64 size=1024){
        const bool singBoxLx = assetName.startsWith(QStringLiteral("sing-box-"));
        const QString releaseUrl = singBoxLx
            ? QStringLiteral("https://github.com/Leadaxe/sing-box-lx/releases/tag/%1").arg(tag)
            : QStringLiteral("https://github.com/example/core/releases/tag/%1").arg(tag);
        const QString assetUrl = singBoxLx
            ? QStringLiteral("https://github.com/Leadaxe/sing-box-lx/releases/download/%1/%2").arg(tag, assetName)
            : QStringLiteral("https://github.com/example/core/releases/download/v1/archive.zip");
        QJsonObject asset{{QStringLiteral("name"),assetName},
            {QStringLiteral("browser_download_url"),assetUrl},
            {QStringLiteral("digest"),digest},{QStringLiteral("size"),static_cast<double>(size)}};
        QJsonObject root{{QStringLiteral("tag_name"),tag},{QStringLiteral("html_url"),releaseUrl},
            {QStringLiteral("draft"),draft},{QStringLiteral("prerelease"),prerelease},
            {QStringLiteral("assets"),QJsonArray{asset}}};
        return QJsonDocument(root).toJson(QJsonDocument::Compact);
    }
private slots:
    void archiveNamesMatchOfficialPlatforms(){
        QCOMPARE(CoreReleaseManager::expectedArchiveName(CoreType::Xray,QStringLiteral("v1"),false),QStringLiteral("Xray-linux-64.zip"));
        QCOMPARE(CoreReleaseManager::expectedArchiveName(CoreType::Xray,QStringLiteral("v1"),true),QStringLiteral("Xray-windows-64.zip"));
        QCOMPARE(CoreReleaseManager::expectedArchiveName(CoreType::SingBox,QStringLiteral("v1.14.7"),false),QStringLiteral("sing-box-1.14.7-linux-amd64.tar.gz"));
        QCOMPARE(CoreReleaseManager::expectedArchiveName(CoreType::SingBox,QStringLiteral("v1.14.7"),true),QStringLiteral("sing-box-1.14.7-windows-amd64.zip"));
        QVERIFY(CoreReleaseManager::expectedArchiveName(CoreType::External,QStringLiteral("v1"),false).isEmpty());
    }
    void singBoxLxArchiveNamesMatchPublishedPlatforms() {
        QCOMPARE(CoreReleaseManager::expectedSingBoxLxArchiveName(QStringLiteral("v1.14.9-lx.56"), false),
                 QStringLiteral("sing-box-1.14.9-lx.56-linux-amd64.tar.gz"));
        QCOMPARE(CoreReleaseManager::expectedSingBoxLxArchiveName(QStringLiteral("v1.14.9-lx.56"), false, QStringLiteral("aarch64")),
                 QStringLiteral("sing-box-1.14.9-lx.56-linux-arm64.tar.gz"));
        QCOMPARE(CoreReleaseManager::expectedSingBoxLxArchiveName(QStringLiteral("v1.14.9-lx.56"), false, QStringLiteral("armv7l")),
                 QStringLiteral("sing-box-1.14.9-lx.56-linux-armv7.tar.gz"));
        QCOMPARE(CoreReleaseManager::expectedSingBoxLxArchiveName(QStringLiteral("v1.14.9-lx.56"), true),
                 QStringLiteral("sing-box-1.14.9-lx.56-windows-amd64.zip"));
        QCOMPARE(CoreReleaseManager::expectedSingBoxLxArchiveName(QStringLiteral("v1.14.9-lx.56"), true, QStringLiteral("arm64")),
                 QStringLiteral("sing-box-1.14.9-lx.56-windows-arm64.zip"));
        QVERIFY(CoreReleaseManager::expectedSingBoxLxArchiveName(QStringLiteral("v1.14.9-lx.56"), false, QStringLiteral("riscv64")).isEmpty());
    }

    void rejectsUnreviewedSingBoxLxReleaseVersion() {
        const auto json = metadata(QStringLiteral("v1.15.0-lx.1"),
            QStringLiteral("sing-box-1.15.0-lx.1-linux-amd64.tar.gz"));
        QString tag, error;
        CoreReleaseAssetInfo asset;
        QVERIFY(!CoreReleaseManager::selectSingBoxLxReleaseAsset(
            json, false, &tag, &asset, &error));
        QVERIFY(error.contains(QStringLiteral("Unreviewed sing-box-lx release")));
        QCOMPARE(SingBoxRuntimeInfo::supportedSingBoxLxVersion(), QStringLiteral("1.14.9-lx.56"));
    }

    void selectsSingBoxLxStableAssetAndPublishedDigest() {
        const auto json = metadata(QStringLiteral("v1.14.9-lx.56"),
            QStringLiteral("sing-box-1.14.9-lx.56-linux-amd64.tar.gz"));
        QString tag, error;
        CoreReleaseAssetInfo asset;
        QVERIFY2(CoreReleaseManager::selectSingBoxLxReleaseAsset(json, false, &tag, &asset, &error), qPrintable(error));
        QCOMPARE(tag, QStringLiteral("v1.14.9-lx.56"));
        QCOMPARE(asset.name, QStringLiteral("sing-box-1.14.9-lx.56-linux-amd64.tar.gz"));
        QCOMPARE(asset.size, 1024);
        QCOMPARE(asset.sha256, QByteArray("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"));
        const auto wrongPlatform = metadata(QStringLiteral("v1.14.9-lx.56"),
            QStringLiteral("sing-box-1.14.9-lx.56-windows-amd64.zip"));
        QVERIFY(!CoreReleaseManager::selectSingBoxLxReleaseAsset(wrongPlatform, false, &tag, &asset, &error));
        const auto prerelease = metadata(QStringLiteral("v1.14.9-lx.56"),
            QStringLiteral("sing-box-1.14.9-lx.56-linux-amd64.tar.gz"),
            QStringLiteral("sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"),
            false, true);
        QVERIFY(!CoreReleaseManager::selectSingBoxLxReleaseAsset(prerelease, false, &tag, &asset, &error));
    }

    void selectsReleaseAssetAndDigest(){
        const auto json=metadata(QStringLiteral("v26.11.9"),QStringLiteral("Xray-linux-64.zip"));
        QString tag,error;CoreReleaseAssetInfo asset;
        QVERIFY2(CoreReleaseManager::selectReleaseAsset(json,CoreType::Xray,false,&tag,&asset,&error),qPrintable(error));
        QCOMPARE(tag,QStringLiteral("v26.11.9"));QCOMPARE(asset.name,QStringLiteral("Xray-linux-64.zip"));
        QCOMPARE(asset.sha256,QByteArray("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"));
        QCOMPARE(asset.size,1024);QVERIFY(asset.downloadUrl.isValid());
    }
    void selectsArchitectureSpecificReleaseArchives(){
        QCOMPARE(CoreReleaseManager::expectedArchiveName(CoreType::Xray,QStringLiteral("v1"),false,QStringLiteral("aarch64")),QStringLiteral("Xray-linux-arm64-v8a.zip"));
        QCOMPARE(CoreReleaseManager::expectedArchiveName(CoreType::Xray,QStringLiteral("v1"),true,QStringLiteral("arm64")),QStringLiteral("Xray-windows-arm64-v8a.zip"));
        QCOMPARE(CoreReleaseManager::expectedArchiveName(CoreType::SingBox,QStringLiteral("v1.14.9"),false,QStringLiteral("aarch64")),QStringLiteral("sing-box-1.14.9-linux-arm64.tar.gz"));
        QCOMPARE(CoreReleaseManager::expectedArchiveName(CoreType::SingBox,QStringLiteral("v1.14.9"),true,QStringLiteral("arm64")),QStringLiteral("sing-box-1.14.9-windows-arm64.zip"));
        QCOMPARE(CoreReleaseManager::expectedArchiveName(CoreType::Xray,QStringLiteral("v1"),false,QStringLiteral("armv5l")),QStringLiteral("Xray-linux-arm32-v5.zip"));
        QCOMPARE(CoreReleaseManager::expectedArchiveName(CoreType::Xray,QStringLiteral("v1"),false,QStringLiteral("armv6l")),QStringLiteral("Xray-linux-arm32-v6.zip"));
        QCOMPARE(CoreReleaseManager::expectedArchiveName(CoreType::Xray,QStringLiteral("v1"),false,QStringLiteral("armv7l")),QStringLiteral("Xray-linux-arm32-v7a.zip"));
        QCOMPARE(CoreReleaseManager::expectedArchiveName(CoreType::SingBox,QStringLiteral("v1.14.9"),false,QStringLiteral("i686")),QStringLiteral("sing-box-1.14.9-linux-386.tar.gz"));
        QCOMPARE(CoreReleaseManager::expectedArchiveName(CoreType::SingBox,QStringLiteral("v1.14.9"),false,QStringLiteral("armv5l")),QStringLiteral("sing-box-1.14.9-linux-armv5.tar.gz"));
        QCOMPARE(CoreReleaseManager::expectedArchiveName(CoreType::SingBox,QStringLiteral("v1.14.9"),false,QStringLiteral("armv6l")),QStringLiteral("sing-box-1.14.9-linux-armv6.tar.gz"));
        QVERIFY(CoreReleaseManager::expectedArchiveName(CoreType::SingBox,QStringLiteral("v1.14.9"),false,QStringLiteral("armv7l")).isEmpty());
        QVERIFY(CoreReleaseManager::expectedArchiveName(CoreType::Xray,QStringLiteral("v1"),true,QStringLiteral("armv7")).isEmpty());
        const auto armMetadata = metadata(QStringLiteral("v26.11.9"),QStringLiteral("Xray-linux-arm64-v8a.zip"));
        QString tag,error;CoreReleaseAssetInfo asset;
        QVERIFY2(CoreReleaseManager::selectReleaseAsset(armMetadata,CoreType::Xray,false,&tag,&asset,&error,QStringLiteral("aarch64")),qPrintable(error));
        QCOMPARE(asset.name,QStringLiteral("Xray-linux-arm64-v8a.zip"));
    }

    void rejectsUntrustedReleaseDownloadHosts() {
        QString tag, error;
        CoreReleaseAssetInfo asset;
        const auto untrusted = metadata(QStringLiteral("v1"), QStringLiteral("Xray-linux-64.zip"))
            .replace("https://github.com/example/core/releases/download/v1/archive.zip",
                     "https://attacker.example/core/archive.zip");
        QVERIFY(!CoreReleaseManager::selectReleaseAsset(untrusted, CoreType::Xray, false, &tag, &asset, &error));
        QVERIFY(error.contains(QStringLiteral("No compatible")));
        const auto userInfo = metadata(QStringLiteral("v1"), QStringLiteral("Xray-linux-64.zip"))
            .replace("https://github.com/example/core/releases/download/v1/archive.zip",
                     "https://github.com@attacker.example/core/archive.zip");
        QVERIFY(!CoreReleaseManager::selectReleaseAsset(userInfo, CoreType::Xray, false, &tag, &asset, &error));
    }
    void rejectsWrongPlatformAsset(){
        QString tag,error;CoreReleaseAssetInfo asset;
        QVERIFY(!CoreReleaseManager::selectReleaseAsset(metadata(QStringLiteral("v1"),QStringLiteral("Xray-windows-64.zip")),CoreType::Xray,false,&tag,&asset,&error));
        QVERIFY(error.contains(QStringLiteral("No compatible")));
    }
    void rejectsMissingOrMalformedDigest(){
        QString tag,error;CoreReleaseAssetInfo asset;
        QVERIFY(!CoreReleaseManager::selectReleaseAsset(metadata(QStringLiteral("v1"),QStringLiteral("Xray-linux-64.zip"),QStringLiteral("sha256:bad")),CoreType::Xray,false,&tag,&asset,&error));
        QVERIFY(!CoreReleaseManager::selectReleaseAsset(metadata(QStringLiteral("v1"),QStringLiteral("Xray-linux-64.zip"),QStringLiteral("sha512:")+QString(64,'a')),CoreType::Xray,false,&tag,&asset,&error));
    }
    void rejectsDraftAndPrerelease(){
        QString tag,error;CoreReleaseAssetInfo asset;
        QVERIFY(!CoreReleaseManager::selectReleaseAsset(metadata(QStringLiteral("v1"),QStringLiteral("Xray-linux-64.zip"),QStringLiteral("sha256:")+QString(64,'a'),true),CoreType::Xray,false,&tag,&asset,&error));
        QVERIFY(error.contains(QStringLiteral("stable")));
        QVERIFY(!CoreReleaseManager::selectReleaseAsset(metadata(QStringLiteral("v1"),QStringLiteral("Xray-linux-64.zip"),QStringLiteral("sha256:")+QString(64,'a'),false,true),CoreType::Xray,false,&tag,&asset,&error));
    }
    void rejectsInvalidSizesAndJson(){
        QString tag,error;CoreReleaseAssetInfo asset;
        QVERIFY(!CoreReleaseManager::selectReleaseAsset(QByteArray("{broken"),CoreType::Xray,false,&tag,&asset,&error));
        QVERIFY(!CoreReleaseManager::selectReleaseAsset(metadata(QStringLiteral("v1"),QStringLiteral("Xray-linux-64.zip"),QStringLiteral("sha256:")+QString(64,'a'),false,false,0),CoreType::Xray,false,&tag,&asset,&error));
        QVERIFY(!CoreReleaseManager::selectReleaseAsset(metadata(QStringLiteral("v1"),QStringLiteral("Xray-linux-64.zip"),QStringLiteral("sha256:")+QString(64,'a'),false,false,251ll*1024*1024),CoreType::Xray,false,&tag,&asset,&error));
    }
};
QTEST_APPLESS_MAIN(CoreReleaseManagerTest)
#include "test_core_release_manager.moc"
