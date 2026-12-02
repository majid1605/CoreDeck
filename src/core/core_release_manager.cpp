#include "core/core_release_manager.h"
#include <QCryptographicHash>
#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProgressDialog>
#include <QProcess>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QTimer>
#include <QWidget>
#include <algorithm>

namespace coredeck {
namespace {
QByteArray requestBytes(QNetworkAccessManager& manager,const QUrl& url,QString* error){
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader,QStringLiteral("CoreDeck-CoreManager/1.0"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::NoLessSafeRedirectPolicy);
    QEventLoop loop;QNetworkReply* reply=manager.get(request);QTimer timeout;timeout.setSingleShot(true);
    QObject::connect(reply,&QNetworkReply::finished,&loop,&QEventLoop::quit);
    QObject::connect(&timeout,&QTimer::timeout,reply,&QNetworkReply::abort);
    timeout.start(120000);loop.exec();
    const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const auto networkError=reply->error();const QString networkMessage=reply->errorString();
    const QByteArray bytes=reply->readAll();reply->deleteLater();
    if(networkError!=QNetworkReply::NoError||status<200||status>=300){
        if(error)*error=QStringLiteral("Release metadata request failed (%1): %2").arg(status).arg(networkMessage);
        return {};
    }
    return bytes;
}
QString releaseRepository(CoreType type){return type==CoreType::Xray?QStringLiteral("XTLS/Xray-core"):QStringLiteral("SagerNet/sing-box");}
bool isTrustedReleaseHost(const QUrl& url, bool allowAssetCdn) {
    if (!url.isValid() || url.scheme().compare(QStringLiteral("https"), Qt::CaseInsensitive) != 0 ||
        !url.userInfo().isEmpty() || (url.port(-1) != -1 && url.port(-1) != 443))
        return false;
    const QString host = url.host().toLower();
    if (host == QStringLiteral("github.com")) return true;
    return allowAssetCdn && (host == QStringLiteral("release-assets.githubusercontent.com") ||
                             host == QStringLiteral("objects.githubusercontent.com"));
}
QByteArray downloadReleaseArchive(QNetworkAccessManager& manager, QUrl url,
                                  QProgressDialog& progress, qint64 expectedSize, QString* error) {
    for (int redirectCount = 0; redirectCount <= 5; ++redirectCount) {
        if (!isTrustedReleaseHost(url, true)) {
            if (error) *error = QStringLiteral("Release download redirected to an untrusted host.");
            return {};
        }
        QNetworkRequest request(url);
        request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("CoreDeck-CoreManager/1.0"));
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        QEventLoop loop;
        QNetworkReply* reply = manager.get(request);
        QTimer timeout;
        timeout.setSingleShot(true);
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        QObject::connect(&progress, &QProgressDialog::canceled, reply, &QNetworkReply::abort);
        QObject::connect(reply, &QNetworkReply::downloadProgress, &progress,
            [&](qint64 received, qint64 total) {
                if (received > expectedSize || received > 250ll * 1024 * 1024) {
                    reply->abort();
                    return;
                }
                if (total > 0) progress.setValue(static_cast<int>(received * 100 / total));
            });
        QObject::connect(&timeout, &QTimer::timeout, reply, &QNetworkReply::abort);
        timeout.start(300000);
        loop.exec();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QUrl redirect = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
        const auto networkError = reply->error();
        const QString networkMessage = reply->errorString();
        const QByteArray bytes = reply->readAll();
        reply->deleteLater();
        if (progress.wasCanceled()) {
            if (error) *error = QStringLiteral("Core download was cancelled.");
            return {};
        }
        if (status >= 300 && status < 400) {
            if (redirect.isEmpty() || redirectCount == 5) {
                if (error) *error = QStringLiteral("Release download returned an invalid or excessive redirect.");
                return {};
            }
            url = url.resolved(redirect);
            continue;
        }
        if (networkError != QNetworkReply::NoError || status < 200 || status >= 300) {
            if (error) *error = QStringLiteral("Core download failed (%1): %2").arg(status).arg(networkMessage);
            return {};
        }
        if (bytes.size() > expectedSize || bytes.size() > 250ll * 1024 * 1024) {
            if (error) *error = QStringLiteral("Downloaded archive exceeded the official release size.");
            return {};
        }
        return bytes;
    }
    if (error) *error = QStringLiteral("Release download exceeded the redirect limit.");
    return {};
}

}
QString CoreReleaseManager::expectedArchiveName(CoreType type,const QString& tag,bool windows){
    if(type==CoreType::Xray)return windows?QStringLiteral("Xray-windows-64.zip"):QStringLiteral("Xray-linux-64.zip");
    if(type!=CoreType::SingBox)return {};
    const QString version=tag.startsWith('v')?tag.mid(1):tag;
    return windows?QStringLiteral("sing-box-%1-windows-amd64.zip").arg(version):QStringLiteral("sing-box-%1-linux-amd64.tar.gz").arg(version);
}
bool CoreReleaseManager::selectReleaseAsset(const QByteArray& metadata,CoreType type,bool windows,QString* tag,CoreReleaseAssetInfo* selected,QString* error){
    if(!selected||!tag){if(error)*error=QStringLiteral("Release asset output parameters are required.");return false;}
    *selected=CoreReleaseAssetInfo{};tag->clear();
    QJsonParseError parseError;const auto release=QJsonDocument::fromJson(metadata,&parseError);
    if(parseError.error!=QJsonParseError::NoError||!release.isObject()){if(error)*error=QStringLiteral("Official release metadata is not valid JSON.");return false;}
    const auto root=release.object();
    if(root.value(QStringLiteral("draft")).toBool()||root.value(QStringLiteral("prerelease")).toBool()){
        if(error)*error=QStringLiteral("The upstream API did not return a stable release.");return false;
    }
    *tag=root.value(QStringLiteral("tag_name")).toString();
    if(tag->isEmpty()){if(error)*error=QStringLiteral("Release tag is missing.");return false;}
    const QString wanted=expectedArchiveName(type,*tag,windows);
    for(const auto& item:root.value(QStringLiteral("assets")).toArray()){
        const auto asset=item.toObject();if(asset.value(QStringLiteral("name")).toString()!=wanted)continue;
        selected->name=wanted;selected->downloadUrl=QUrl(asset.value(QStringLiteral("browser_download_url")).toString());
        selected->size=static_cast<qint64>(asset.value(QStringLiteral("size")).toDouble());
        const QString digest=asset.value(QStringLiteral("digest")).toString();
        if(digest.startsWith(QStringLiteral("sha256:")))selected->sha256=digest.mid(7).toLatin1();
        break;
    }
    const bool validDigest=selected->sha256.size()==64&&std::all_of(selected->sha256.cbegin(),selected->sha256.cend(),[](char ch){
        return (ch>='0'&&ch<='9')||(ch>='a'&&ch<='f')||(ch>='A'&&ch<='F');
    });
    if(!selected->downloadUrl.isValid()||selected->downloadUrl.isEmpty()||!isTrustedReleaseHost(selected->downloadUrl,false)||!validDigest){
        if(error)*error=QStringLiteral("No compatible HTTPS x86_64 release archive with a valid published SHA-256 digest was found (%1).").arg(wanted);return false;
    }
    if(selected->size<=0||selected->size>250ll*1024*1024){if(error)*error=QStringLiteral("Release archive size is outside the permitted 1–250 MiB range.");return false;}
    return true;
}
bool CoreReleaseManager::installLatest(QWidget* parent,CoreType type,const QString& destinationDirectory,QString* installedVersion,QString* error){
    if(type!=CoreType::Xray&&type!=CoreType::SingBox){if(error)*error=QStringLiteral("Unsupported core type.");return false;}
    QNetworkAccessManager manager;
    const QUrl api(QStringLiteral("https://api.github.com/repos/%1/releases/latest").arg(releaseRepository(type)));
    const QByteArray metadata=requestBytes(manager,api,error);if(metadata.isEmpty())return false;
    QString tag;CoreReleaseAssetInfo selected;
#ifdef Q_OS_WIN
    constexpr bool windows=true;
#else
    constexpr bool windows=false;
#endif
    if(!selectReleaseAsset(metadata,type,windows,&tag,&selected,error))return false;
    QProgressDialog progress(QStringLiteral("Downloading %1 %2…").arg(coreTypeName(type),tag),QStringLiteral("Cancel"),0,100,parent);
    progress.setWindowTitle(QStringLiteral("Core Manager — verified download"));progress.setWindowModality(Qt::WindowModal);progress.setMinimumDuration(0);progress.show();
    QString downloadError;
    const QByteArray archive = downloadReleaseArchive(manager, selected.downloadUrl, progress, selected.size, &downloadError);
    if (progress.wasCanceled()) { if (error) *error = QStringLiteral("Core download was cancelled."); return false; }
    if (archive.isEmpty()) { if (error) *error = downloadError.isEmpty() ? QStringLiteral("Core download returned an empty archive.") : downloadError; return false; }
    if(archive.isEmpty()||archive.size()!=selected.size||archive.size()>250ll*1024*1024){if(error)*error=QStringLiteral("Downloaded archive size does not match the official release metadata.");return false;}
    progress.setLabelText(QStringLiteral("Verifying SHA-256…"));progress.setValue(0);QCoreApplication::processEvents();
    const QByteArray actual=QCryptographicHash::hash(archive,QCryptographicHash::Sha256).toHex();
    if(actual.compare(selected.sha256,Qt::CaseInsensitive)!=0){if(error)*error=QStringLiteral("SHA-256 mismatch. The downloaded core was rejected.");return false;}
    if(!QDir().mkpath(destinationDirectory)){if(error)*error=QStringLiteral("Cannot create managed core directory: %1").arg(destinationDirectory);return false;}
    QTemporaryDir staging(QDir(destinationDirectory).filePath(QStringLiteral(".coredeck-stage-XXXXXX")));
    if(!staging.isValid()){if(error)*error=QStringLiteral("Cannot create a secure staging directory.");return false;}
    const QString archivePath=staging.filePath(selected.name);QFile archiveFile(archivePath);
    if(!archiveFile.open(QIODevice::WriteOnly)||archiveFile.write(archive)!=archive.size()){if(error)*error=QStringLiteral("Cannot save verified release archive.");return false;}
    archiveFile.close();progress.setLabelText(QStringLiteral("Extracting and validating core…"));progress.setValue(30);QCoreApplication::processEvents();
    QProcess extractor;extractor.setWorkingDirectory(staging.path());
#ifdef Q_OS_WIN
    extractor.start(QStringLiteral("tar"),{QStringLiteral("-xf"),archivePath});
#else
    if(selected.name.endsWith(QStringLiteral(".zip"),Qt::CaseInsensitive))
        extractor.start(QStringLiteral("unzip"),{QStringLiteral("-q"),archivePath,QStringLiteral("-d"),staging.path()});
    else
        extractor.start(QStringLiteral("tar"),{QStringLiteral("-xf"),archivePath});
#endif
    if(!extractor.waitForStarted(5000)||!extractor.waitForFinished(120000)||extractor.exitStatus()!=QProcess::NormalExit||extractor.exitCode()!=0){
        if(extractor.state()!=QProcess::NotRunning){extractor.kill();extractor.waitForFinished();}
#ifdef Q_OS_WIN
        const QString extractorHint=QStringLiteral("the Windows tar utility");
#else
        const QString extractorHint=selected.name.endsWith(QStringLiteral(".zip"),Qt::CaseInsensitive)?QStringLiteral("the unzip utility"):QStringLiteral("the tar utility");
#endif
        if(error)*error=QStringLiteral("Archive extraction failed. Ensure %1 is installed and retry: %2").arg(extractorHint,QString::fromLocal8Bit(extractor.readAllStandardError()));return false;
    }
#ifdef Q_OS_WIN
    const QString executableName=type==CoreType::Xray?QStringLiteral("xray.exe"):QStringLiteral("sing-box.exe");
#else
    const QString executableName=type==CoreType::Xray?QStringLiteral("xray"):QStringLiteral("sing-box");
#endif
    QString extracted;QDirIterator it(staging.path(),QStringList{executableName},QDir::Files,QDirIterator::Subdirectories);
    if(it.hasNext())extracted=it.next();
    if(extracted.isEmpty()){if(error)*error=QStringLiteral("The verified archive did not contain %1.").arg(executableName);return false;}
#ifndef Q_OS_WIN
    QFile::setPermissions(extracted,QFile::permissions(extracted)|QFileDevice::ExeOwner|QFileDevice::ExeGroup|QFileDevice::ExeOther);
#endif
    QProcess version;version.start(extracted,{QStringLiteral("version")});
    if(!version.waitForStarted(5000)||!version.waitForFinished(10000)||version.exitStatus()!=QProcess::NormalExit||version.exitCode()!=0){
        if(version.state()!=QProcess::NotRunning){version.kill();version.waitForFinished();}
        if(error)*error=QStringLiteral("The extracted core failed its version check: %1").arg(QString::fromLocal8Bit(version.readAllStandardOutput()+version.readAllStandardError()));return false;
    }
    const QString output=QString::fromLocal8Bit(version.readAllStandardOutput()+version.readAllStandardError()).trimmed();
    if(type==CoreType::Xray){
        for(const QString& dataName:{QStringLiteral("geoip.dat"),QStringLiteral("geosite.dat")}){
            QDirIterator dataIterator(staging.path(),QStringList{dataName},QDir::Files,QDirIterator::Subdirectories);
            if(!dataIterator.hasNext())continue;
            QFile source(dataIterator.next());
            if(!source.open(QIODevice::ReadOnly)){if(error)*error=QStringLiteral("Cannot read Xray data file %1: %2").arg(dataName,source.errorString());return false;}
            const QByteArray contents=source.readAll();
            if(source.error()!=QFile::NoError){if(error)*error=QStringLiteral("Cannot read complete Xray data file %1: %2").arg(dataName,source.errorString());return false;}
            QSaveFile destination(QDir(destinationDirectory).filePath(dataName));
            if(!destination.open(QIODevice::WriteOnly)||destination.write(contents)!=contents.size()||!destination.commit()){
                if(error)*error=QStringLiteral("Cannot install Xray data file %1: %2").arg(dataName,destination.errorString());return false;
            }
        }
    }
    progress.setLabelText(QStringLiteral("Installing verified core…"));progress.setValue(80);QCoreApplication::processEvents();
    const QString target=QDir(destinationDirectory).filePath(executableName);const QString backup=target+QStringLiteral(".previous");
    if(QFileInfo::exists(backup)&&!QFile::remove(backup)){if(error)*error=QStringLiteral("Cannot remove previous core backup: %1").arg(backup);return false;}
    const bool hadOld=QFileInfo::exists(target);
    if(hadOld&&!QFile::rename(target,backup)){if(error)*error=QStringLiteral("Cannot replace the existing core. It may still be running or locked.");return false;}
    if(!QFile::copy(extracted,target)){
        if(hadOld)QFile::rename(backup,target);
        if(error)*error=QStringLiteral("Cannot install the verified core binary.");return false;
    }
#ifndef Q_OS_WIN
    QFile::setPermissions(target,QFile::permissions(target)|QFileDevice::ExeOwner|QFileDevice::ExeGroup|QFileDevice::ExeOther);
#endif
    QProcess finalCheck;finalCheck.start(target,{QStringLiteral("version")});
    if(!finalCheck.waitForStarted(5000)||!finalCheck.waitForFinished(10000)||finalCheck.exitStatus()!=QProcess::NormalExit||finalCheck.exitCode()!=0){
        QFile::remove(target);if(hadOld)QFile::rename(backup,target);
        if(error)*error=QStringLiteral("Installed core failed its post-install version check; previous version was restored.");return false;
    }
    if(installedVersion)*installedVersion=output;
    progress.setValue(100);progress.close();return true;
}
} // namespace coredeck
