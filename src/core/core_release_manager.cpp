#include "core/core_release_manager.h"
#include "core/singbox_runtime_info.h"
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
#include <QProcess>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QSysInfo>
#include <QTimer>
#include <algorithm>

namespace coredeck {
namespace {
QByteArray requestBytes(QNetworkAccessManager& manager,const QUrl& url,QString* error){
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader,QStringLiteral("CoreDeck-CoreManager/1.0"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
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
    if (host == QStringLiteral("github.com") || host == QStringLiteral("dist.torproject.org") || host == QStringLiteral("archive.torproject.org")) return true;
    return allowAssetCdn && (host == QStringLiteral("release-assets.githubusercontent.com") ||
                             host == QStringLiteral("objects.githubusercontent.com"));
}
QByteArray downloadWithCurl(const QUrl& url, qint64 expectedSize, QString* error) {
    QTemporaryDir temporary;
    if (!temporary.isValid()) {
        if (error) *error = QStringLiteral("Cannot create a temporary directory for the fallback downloader.");
        return {};
    }
    const QString archivePath = temporary.filePath(QStringLiteral("release-archive.download"));
    QProcess curl;
    curl.setProcessChannelMode(QProcess::SeparateChannels);
    curl.start(QStringLiteral("curl"), {
        QStringLiteral("--silent"), QStringLiteral("--show-error"),
        QStringLiteral("--location"), QStringLiteral("--fail"),
        QStringLiteral("--retry"), QStringLiteral("3"),
        QStringLiteral("--retry-all-errors"),
        QStringLiteral("--connect-timeout"), QStringLiteral("20"),
        QStringLiteral("--max-time"), QStringLiteral("300"),
        QStringLiteral("--max-filesize"), QString::number(expectedSize),
        QStringLiteral("--proto"), QStringLiteral("=https"),
        QStringLiteral("--proto-redir"), QStringLiteral("=https"),
        QStringLiteral("--output"), archivePath,
        QStringLiteral("--write-out"), QStringLiteral("%{url_effective}"),
        url.toString(QUrl::FullyEncoded)
    });
    if (!curl.waitForStarted(5000) || !curl.waitForFinished(310000) ||
        curl.exitStatus() != QProcess::NormalExit || curl.exitCode() != 0) {
        if (curl.state() != QProcess::NotRunning) {
            curl.kill();
            curl.waitForFinished();
        }
        const QString details = QString::fromLocal8Bit(curl.readAllStandardError()).trimmed();
        if (error) *error = details.isEmpty()
            ? QStringLiteral("Qt download failed and the curl fallback could not complete. Install curl and retry.")
            : QStringLiteral("Qt download failed; curl fallback also failed: %1").arg(details);
        return {};
    }
    const QUrl effectiveUrl(QString::fromUtf8(curl.readAllStandardOutput()).trimmed());
    if (!isTrustedReleaseHost(effectiveUrl, true)) {
        if (error) *error = QStringLiteral("The fallback downloader ended at an untrusted HTTPS host; the archive was rejected.");
        return {};
    }
    QFile archive(archivePath);
    if (!archive.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("The fallback downloader did not produce a readable archive.");
        return {};
    }
    if (archive.size() <= 0 || archive.size() > expectedSize || archive.size() > 250ll * 1024 * 1024) {
        if (error) *error = QStringLiteral("The fallback download size is outside the permitted release archive limit.");
        return {};
    }
    return archive.readAll();
}

QByteArray downloadReleaseArchive(QNetworkAccessManager& manager, QUrl url,
                                  qint64 expectedSize, QString* error) {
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
        QObject::connect(&timeout, &QTimer::timeout, reply, &QNetworkReply::abort);
        timeout.start(300000);
        loop.exec();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QUrl redirect = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
        const auto networkError = reply->error();
        const QString networkMessage = reply->errorString();
        const QByteArray bytes = reply->readAll();
        reply->deleteLater();
        if (status >= 300 && status < 400) {
            if (redirect.isEmpty() || redirectCount == 5) {
                if (error) *error = QStringLiteral("Release download returned an invalid or excessive redirect.");
                return {};
            }
            url = url.resolved(redirect);
            continue;
        }
        if (networkError != QNetworkReply::NoError || status < 200 || status >= 300) {
            // Some networks close Qt's TLS connection to Tor/GitHub asset CDNs
            // before a response body is delivered. Retry through the system
            // curl TLS stack, still enforcing HTTPS and an allow-listed final host.
            QString fallbackError;
            const QByteArray fallback = downloadWithCurl(url, expectedSize, &fallbackError);
            if (!fallback.isEmpty()) return fallback;
            if (error) *error = QStringLiteral("Core download failed (%1): %2. %3")
                .arg(status).arg(networkMessage, fallbackError);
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
QString CoreReleaseManager::expectedArchiveName(CoreType type,const QString& tag,bool windows,const QString& architecture){
    const QString arch = architecture.trimmed().toLower();
    const bool x64 = arch == QStringLiteral("x86_64") || arch == QStringLiteral("amd64") || arch == QStringLiteral("x64");
    const bool arm64 = arch == QStringLiteral("aarch64") || arch == QStringLiteral("arm64");
    const bool x86 = arch == QStringLiteral("i386") || arch == QStringLiteral("i686") || arch == QStringLiteral("x86");
    const bool armv5 = arch == QStringLiteral("armv5") || arch == QStringLiteral("armv5l");
    const bool armv6 = arch == QStringLiteral("armv6") || arch == QStringLiteral("armv6l");
    const bool armv7 = arch == QStringLiteral("armv7") || arch == QStringLiteral("armv7l") || arch == QStringLiteral("armv8l");
    if(type==CoreType::Xray){
        if(windows){
            if(x64)return QStringLiteral("Xray-windows-64.zip");
            if(arm64)return QStringLiteral("Xray-windows-arm64-v8a.zip");
            if(x86)return QStringLiteral("Xray-windows-32.zip");
            return {};
        }
        if(x64)return QStringLiteral("Xray-linux-64.zip");
        if(arm64)return QStringLiteral("Xray-linux-arm64-v8a.zip");
        if(armv5)return QStringLiteral("Xray-linux-arm32-v5.zip");
        if(armv6)return QStringLiteral("Xray-linux-arm32-v6.zip");
        if(x86)return QStringLiteral("Xray-linux-32.zip");
        if(armv7)return QStringLiteral("Xray-linux-arm32-v7a.zip");
        return {};
    }
    if(type!=CoreType::SingBox)return {};
    const QString version=tag.startsWith('v')?tag.mid(1):tag;
    if(windows){
        if(x64)return QStringLiteral("sing-box-%1-windows-amd64.zip").arg(version);
        if(arm64)return QStringLiteral("sing-box-%1-windows-arm64.zip").arg(version);
        if(x86)return QStringLiteral("sing-box-%1-windows-386.zip").arg(version);
        return {};
    }
    if(x64)return QStringLiteral("sing-box-%1-linux-amd64.tar.gz").arg(version);
    if(arm64)return QStringLiteral("sing-box-%1-linux-arm64.tar.gz").arg(version);
    if(x86)return QStringLiteral("sing-box-%1-linux-386.tar.gz").arg(version);
    if(armv5)return QStringLiteral("sing-box-%1-linux-armv5.tar.gz").arg(version);
    if(armv6)return QStringLiteral("sing-box-%1-linux-armv6.tar.gz").arg(version);
    return {};
}
bool CoreReleaseManager::selectReleaseAsset(const QByteArray& metadata,CoreType type,bool windows,QString* tag,CoreReleaseAssetInfo* selected,QString* error,const QString& architecture){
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
    const QString wanted=expectedArchiveName(type,*tag,windows,architecture);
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
        if(error)*error=QStringLiteral("No compatible HTTPS release archive for architecture %1 with a valid published SHA-256 digest was found (%2).").arg(architecture, wanted);return false;
    }
    if(selected->size<=0||selected->size>250ll*1024*1024){if(error)*error=QStringLiteral("Release archive size is outside the permitted 1–250 MiB range.");return false;}
    return true;
}
bool CoreReleaseManager::installLatest(CoreType type,const QString& destinationDirectory,QString* installedVersion,QString* error){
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
    if(!selectReleaseAsset(metadata,type,windows,&tag,&selected,error,QSysInfo::currentCpuArchitecture()))return false;
    qDebug() << "Downloading" << coreTypeName(type) << tag << "...";
    QString downloadError;
    const QByteArray archive = downloadReleaseArchive(manager, selected.downloadUrl, selected.size, &downloadError);
    if (archive.isEmpty()) { if (error) *error = downloadError.isEmpty() ? QStringLiteral("Core download returned an empty archive.") : downloadError; return false; }
    if(archive.isEmpty()||archive.size()!=selected.size||archive.size()>250ll*1024*1024){if(error)*error=QStringLiteral("Downloaded archive size does not match the official release metadata.");return false;}
    qDebug() << "Verifying SHA-256...";
    const QByteArray actual=QCryptographicHash::hash(archive,QCryptographicHash::Sha256).toHex();
    if(actual.compare(selected.sha256,Qt::CaseInsensitive)!=0){if(error)*error=QStringLiteral("SHA-256 mismatch. The downloaded core was rejected.");return false;}
    if(!QDir().mkpath(destinationDirectory)){if(error)*error=QStringLiteral("Cannot create managed core directory: %1").arg(destinationDirectory);return false;}
    QTemporaryDir staging(QDir(destinationDirectory).filePath(QStringLiteral(".coredeck-stage-XXXXXX")));
    if(!staging.isValid()){if(error)*error=QStringLiteral("Cannot create a secure staging directory.");return false;}
    const QString archivePath=staging.filePath(selected.name);QFile archiveFile(archivePath);
    if(!archiveFile.open(QIODevice::WriteOnly)||archiveFile.write(archive)!=archive.size()){if(error)*error=QStringLiteral("Cannot save verified release archive.");return false;}
    archiveFile.close();
    qDebug() << "Extracting and validating core...";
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
    qDebug() << "Installing verified core...";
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
    qDebug() << "Core installed successfully:" << output;
    return true;
}

QString CoreReleaseManager::expectedSingBoxLxArchiveName(const QString& tag, bool windows,
                                                                      const QString& architecture) {
    const QString arch = architecture.trimmed().toLower();
    const bool arm64 = arch == QStringLiteral("aarch64") || arch == QStringLiteral("arm64");
    const bool x86 = arch == QStringLiteral("i386") || arch == QStringLiteral("i686") || arch == QStringLiteral("x86");
    const bool armv7 = arch == QStringLiteral("armv7") || arch == QStringLiteral("armv7l") || arch == QStringLiteral("armv8l");
    const bool x64 = arch == QStringLiteral("x86_64") || arch == QStringLiteral("amd64") || arch == QStringLiteral("x64");
    const QString version = tag.startsWith(QLatin1Char('v')) ? tag.mid(1) : tag;
    if (version.isEmpty()) return {};
    QString suffix;
    if (windows) {
        suffix = x64 ? QStringLiteral("windows-amd64.zip")
            : arm64 ? QStringLiteral("windows-arm64.zip")
            : x86 ? QStringLiteral("windows-386-legacy-windows-7.zip") : QString();
    } else {
        suffix = x64 ? QStringLiteral("linux-amd64.tar.gz")
            : arm64 ? QStringLiteral("linux-arm64.tar.gz")
            : armv7 ? QStringLiteral("linux-armv7.tar.gz")
            : x86 ? QStringLiteral("linux-386.tar.gz") : QString();
    }
    return suffix.isEmpty() ? QString() : QStringLiteral("sing-box-%1-%2").arg(version, suffix);
}

bool CoreReleaseManager::selectSingBoxLxReleaseAsset(const QByteArray& metadata, bool windows,
                                                                  QString* tag, CoreReleaseAssetInfo* selected,
                                                                  QString* error, const QString& architecture) {
    if (!tag || !selected) {
        if (error) *error = QStringLiteral("sing-box-lx release asset output parameters are required.");
        return false;
    }
    tag->clear();
    *selected = CoreReleaseAssetInfo{};
    QJsonParseError parseError;
    const QJsonDocument release = QJsonDocument::fromJson(metadata, &parseError);
    if (parseError.error != QJsonParseError::NoError || !release.isObject()) {
        if (error) *error = QStringLiteral("sing-box-lx release metadata is invalid JSON.");
        return false;
    }
    const QJsonObject root = release.object();
    if (root.value(QStringLiteral("draft")).toBool() || root.value(QStringLiteral("prerelease")).toBool()) {
        if (error) *error = QStringLiteral("The sing-box-lx API did not return a stable release.");
        return false;
    }
    *tag = root.value(QStringLiteral("tag_name")).toString().trimmed();
    if (tag->isEmpty()) {
        if (error) *error = QStringLiteral("The sing-box-lx release tag is missing.");
        return false;
    }
    if (*tag != QStringLiteral("v") + SingBoxRuntimeInfo::supportedSingBoxLxVersion()) {
        if (error) *error = QStringLiteral("Unreviewed sing-box-lx release %1 was rejected. CoreDeck currently pins %2; update the compatibility manifest only after reviewing its schema and build tags.")
            .arg(*tag, QStringLiteral("v") + SingBoxRuntimeInfo::supportedSingBoxLxVersion());
        return false;
    }
    const QUrl releasePage(root.value(QStringLiteral("html_url")).toString());
    const QString expectedReleasePage = QStringLiteral("https://github.com/Leadaxe/sing-box-lx/releases/tag/%1").arg(*tag);
    if (releasePage.toString(QUrl::FullyEncoded) != expectedReleasePage) {
        if (error) *error = QStringLiteral("The release metadata did not originate from the pinned sing-box-lx repository and tag.");
        return false;
    }
    const QString wanted = expectedSingBoxLxArchiveName(*tag, windows, architecture);
    if (wanted.isEmpty()) {
        if (error) *error = QStringLiteral("No sing-box-lx release is published for architecture %1.")
            .arg(architecture);
        return false;
    }
    for (const QJsonValue& value : root.value(QStringLiteral("assets")).toArray()) {
        const QJsonObject asset = value.toObject();
        if (asset.value(QStringLiteral("name")).toString() != wanted) continue;
        selected->name = wanted;
        selected->downloadUrl = QUrl(asset.value(QStringLiteral("browser_download_url")).toString());
        selected->size = static_cast<qint64>(asset.value(QStringLiteral("size")).toDouble());
        const QString digest = asset.value(QStringLiteral("digest")).toString();
        if (digest.startsWith(QStringLiteral("sha256:"))) selected->sha256 = digest.mid(7).toLatin1();
        break;
    }
    const bool validDigest = selected->sha256.size() == 64 &&
        std::all_of(selected->sha256.cbegin(), selected->sha256.cend(), [](char ch) {
            return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
        });
    const QString expectedAssetPath = QStringLiteral("/Leadaxe/sing-box-lx/releases/download/%1/%2").arg(*tag, wanted);
    if (selected->name.isEmpty() || !selected->downloadUrl.isValid() ||
        !isTrustedReleaseHost(selected->downloadUrl, false) ||
        selected->downloadUrl.path() != expectedAssetPath ||
        !selected->downloadUrl.query().isEmpty() || !selected->downloadUrl.fragment().isEmpty() || !validDigest ||
        selected->size <= 0 || selected->size > 250ll * 1024 * 1024) {
        if (error) *error = QStringLiteral("No compatible sing-box-lx HTTPS archive with a valid published SHA-256 digest was found (%1).")
            .arg(wanted);
        return false;
    }
    return true;
}

bool CoreReleaseManager::installLatestSingBoxLx(const QString& destinationDirectory,
                                                        QString* installedVersion, QString* error) {
#if !defined(Q_OS_LINUX) && !defined(Q_OS_WIN)
    Q_UNUSED(destinationDirectory)
    Q_UNUSED(installedVersion)
    if (error) *error = QStringLiteral("Automatic sing-box-lx installation is supported on Linux and Windows only.");
    return false;
#else
    QNetworkAccessManager manager;
    const QByteArray metadata = requestBytes(manager,
        QUrl(QStringLiteral("https://api.github.com/repos/Leadaxe/sing-box-lx/releases/tags/v%1").arg(SingBoxRuntimeInfo::supportedSingBoxLxVersion())), error);
    if (metadata.isEmpty()) return false;
    QString tag;
    CoreReleaseAssetInfo selected;
#ifdef Q_OS_WIN
    constexpr bool windows = true;
#else
    constexpr bool windows = false;
#endif
    if (!selectSingBoxLxReleaseAsset(metadata, windows, &tag, &selected, error,
                                     QSysInfo::currentCpuArchitecture())) return false;
    const QByteArray archive = downloadReleaseArchive(manager, selected.downloadUrl, selected.size, error);
    if (archive.isEmpty()) return false;
    if (archive.size() != selected.size ||
        QCryptographicHash::hash(archive, QCryptographicHash::Sha256).toHex().compare(selected.sha256, Qt::CaseInsensitive) != 0) {
        if (error) *error = QStringLiteral("sing-box-lx archive size or SHA-256 verification failed; the archive was rejected.");
        return false;
    }
    if (!QDir().mkpath(destinationDirectory)) {
        if (error) *error = QStringLiteral("Cannot create the sing-box-lx managed directory.");
        return false;
    }
    QTemporaryDir staging(QDir(destinationDirectory).filePath(QStringLiteral(".coredeck-lx-stage-XXXXXX")));
    if (!staging.isValid()) {
        if (error) *error = QStringLiteral("Cannot create a secure sing-box-lx staging directory.");
        return false;
    }
    const QString archivePath = staging.filePath(selected.name);
    QFile archiveFile(archivePath);
    if (!archiveFile.open(QIODevice::WriteOnly) || archiveFile.write(archive) != archive.size()) {
        if (error) *error = QStringLiteral("Cannot write the verified sing-box-lx archive.");
        return false;
    }
    archiveFile.close();
    QProcess extractor;
    extractor.setWorkingDirectory(staging.path());
#ifdef Q_OS_WIN
    extractor.start(QStringLiteral("tar"), {QStringLiteral("-xf"), archivePath});
#else
    extractor.start(QStringLiteral("tar"), {QStringLiteral("-xzf"), archivePath});
#endif
    if (!extractor.waitForStarted(5000) || !extractor.waitForFinished(120000) ||
        extractor.exitStatus() != QProcess::NormalExit || extractor.exitCode() != 0) {
        if (extractor.state() != QProcess::NotRunning) { extractor.kill(); extractor.waitForFinished(); }
        if (error) *error = QStringLiteral("sing-box-lx extraction failed. Ensure the system tar utility is installed: %1")
            .arg(QString::fromLocal8Bit(extractor.readAllStandardError()));
        return false;
    }
#ifdef Q_OS_WIN
    const QString executableName = QStringLiteral("sing-box.exe");
#else
    const QString executableName = QStringLiteral("sing-box");
#endif
    QString extracted;
    QDirIterator iterator(staging.path(), QStringList{executableName}, QDir::Files, QDirIterator::Subdirectories);
    if (iterator.hasNext()) extracted = iterator.next();
    if (extracted.isEmpty()) {
        if (error) *error = QStringLiteral("The verified sing-box-lx archive does not contain %1.").arg(executableName);
        return false;
    }
#ifndef Q_OS_WIN
    QFile::setPermissions(extracted, QFile::permissions(extracted) |
        QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther);
#endif
    const SingBoxRuntimeInfo stagedRuntime = SingBoxRuntimeInfo::probe(extracted, 15000);
    if (!stagedRuntime.valid || !stagedRuntime.singBoxLx) {
        if (error) *error = QStringLiteral("The extracted executable is not the pinned, build-tag-verified sing-box-lx runtime: %1")
            .arg(stagedRuntime.error);
        return false;
    }
    const QString target = QDir(destinationDirectory).filePath(executableName);
    const QString backup = target + QStringLiteral(".previous");
    if (QFileInfo::exists(backup)) {
        if (error) *error = QStringLiteral("A previous sing-box-lx recovery file already exists; preserve or inspect it before updating.");
        return false;
    }
    const bool hadOld = QFileInfo::exists(target);
    if (hadOld && !QFile::rename(target, backup)) {
        if (error) *error = QStringLiteral("Cannot replace sing-box-lx; it may still be running.");
        return false;
    }
    if (!QFile::copy(extracted, target)) {
        const bool restored = !hadOld || QFile::rename(backup, target);
        if (error) *error = restored
            ? QStringLiteral("Cannot install the verified sing-box-lx executable; previous version restored.")
            : QStringLiteral("Cannot install sing-box-lx and rollback failed. Recovery file: %1").arg(backup);
        return false;
    }
#ifndef Q_OS_WIN
    QFile::setPermissions(target, QFile::permissions(target) |
        QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther);
#else
    // Treat the executable and libcronet.dll as one installation transaction.
    // Even legacy archives without Naive support must not inherit a stale DLL
    // from a previous install.
    const QString sourceCronet = QFileInfo(extracted).dir().filePath(QStringLiteral("libcronet.dll"));
    const QString targetCronet = QDir(destinationDirectory).filePath(QStringLiteral("libcronet.dll"));
    const QString backupCronet = targetCronet + QStringLiteral(".previous");
    bool cronetBackupCreated = false;
    if (QFileInfo::exists(backupCronet)) {
        QFile::remove(target);
        const bool restored = !hadOld || QFile::rename(backup, target);
        if (error) *error = restored
            ? QStringLiteral("A previous libcronet.dll recovery file already exists; preserve or inspect it before updating.")
            : QStringLiteral("A previous libcronet.dll recovery file exists and executable rollback failed. Recovery file: %1").arg(backup);
        return false;
    }
    if (QFileInfo::exists(targetCronet)) {
        if (!QFile::rename(targetCronet, backupCronet)) {
            QFile::remove(target);
            const bool restored = !hadOld || QFile::rename(backup, target);
            if (error) *error = restored
                ? QStringLiteral("Cannot stage the existing libcronet.dll; previous executable restored.")
                : QStringLiteral("Cannot stage libcronet.dll and executable rollback failed. Recovery file: %1").arg(backup);
            return false;
        }
        cronetBackupCreated = true;
    }
    if (QFileInfo(sourceCronet).isFile() && !QFile::copy(sourceCronet, targetCronet)) {
        QFile::remove(targetCronet);
        const bool cronetRestored = !cronetBackupCreated || QFile::rename(backupCronet, targetCronet);
        QFile::remove(target);
        const bool executableRestored = !hadOld || QFile::rename(backup, target);
        if (error) *error = cronetRestored && executableRestored
            ? QStringLiteral("Cannot install libcronet.dll; previous installation restored.")
            : QStringLiteral("Cannot install libcronet.dll and rollback was incomplete. Recovery files: %1 ; %2").arg(backup, backupCronet);
        return false;
    }
#endif
    const SingBoxRuntimeInfo installedRuntime = SingBoxRuntimeInfo::probe(target, 15000);
    if (!installedRuntime.valid || !installedRuntime.singBoxLx) {
#ifdef Q_OS_WIN
        QFile::remove(targetCronet);
        const bool cronetRestored = !cronetBackupCreated || QFile::rename(backupCronet, targetCronet);
#endif
        QFile::remove(target);
        const bool executableRestored = !hadOld || QFile::rename(backup, target);
#ifdef Q_OS_WIN
        if (error) *error = cronetRestored && executableRestored
            ? QStringLiteral("Installed sing-box-lx failed its pinned version/build-tag check; previous installation restored: %1").arg(installedRuntime.error)
            : QStringLiteral("Installed sing-box-lx failed validation and rollback was incomplete. Recovery files: %1 ; %2").arg(backup, backupCronet);
#else
        if (error) *error = executableRestored
            ? QStringLiteral("Installed sing-box-lx failed its pinned version/build-tag check; previous version restored: %1").arg(installedRuntime.error)
            : QStringLiteral("Installed sing-box-lx failed validation and rollback was incomplete. Recovery file: %1").arg(backup);
#endif
        return false;
    }
#ifdef Q_OS_WIN
    if (cronetBackupCreated)
        QFile::remove(backupCronet);
#endif
    if (hadOld)
        QFile::remove(backup);
    if (installedVersion) *installedVersion = installedRuntime.version;
    return true;
#endif
}

bool CoreReleaseManager::installTorExpertBundle(const QString& destinationDirectory,
                                                 QString* installedVersion, QString* error) {
#if !defined(Q_OS_LINUX) && !defined(Q_OS_WIN)
    Q_UNUSED(destinationDirectory)
    Q_UNUSED(installedVersion)
    if (error) *error = QStringLiteral("Automatic Tor Expert Bundle installation is supported on Windows and Linux x86_64. Choose a compatible Tor executable manually on this platform.");
    return false;
#else
    const QString architecture = QSysInfo::currentCpuArchitecture().toLower();
    QString architectureName;
    if (architecture.contains(QStringLiteral("x86_64"))) architectureName = QStringLiteral("x86_64");
#ifdef Q_OS_LINUX
    else if (architecture.contains(QStringLiteral("aarch64")) || architecture.contains(QStringLiteral("arm64")))
        architectureName = QStringLiteral("aarch64");
#endif
    if (architectureName.isEmpty()) {
        if (error) *error = QStringLiteral("No verified Tor Expert Bundle is configured for this platform/architecture (%1).").arg(architecture);
        return false;
    }
    const QString bundleVersion = QStringLiteral("16.0.4");
#ifdef Q_OS_WIN
    const QString platformName = QStringLiteral("windows");
    const QString torExecutableName = QStringLiteral("tor.exe");
    const QByteArray expectedSha256("a604c095282582fb7a466a47c945715f0ea148cbe8bbfe71a070970c702dbbd9");
#else
    const QString platformName = QStringLiteral("linux");
    const QString torExecutableName = QStringLiteral("tor");
    const QByteArray expectedSha256 = architectureName == QStringLiteral("aarch64")
        ? QByteArray("e0d3c391e5e94a9052e2a88c3d37548923b6f4a1b6011645d399a0ee7932ce98")
        : QByteArray("a5ac5838df392c793e98170ff86b4de01d85e9ac11a6471e5c8b6b60c83fc6c7");
#endif
    const QUrl bundleUrl(QStringLiteral("https://dist.torproject.org/torbrowser/%1/tor-expert-bundle-%2-%3-%1.tar.gz")
        .arg(bundleVersion, platformName, architectureName));
    QNetworkAccessManager manager;
    QString downloadError;
    const QByteArray archive = downloadReleaseArchive(manager, bundleUrl, 240ll * 1024 * 1024, &downloadError);
    if (archive.isEmpty()) {
        if (error) *error = downloadError.isEmpty() ? QStringLiteral("Tor Expert Bundle download returned no data.") : downloadError;
        return false;
    }
    // Pinned to Tor Project's signed-build SHA-256 manifest for the selected platform.
    const QByteArray actualSha256 = QCryptographicHash::hash(archive, QCryptographicHash::Sha256).toHex();
    if (actualSha256.compare(expectedSha256, Qt::CaseInsensitive) != 0) {
        if (error) *error = QStringLiteral("Tor Expert Bundle SHA-256 verification failed. The downloaded archive was rejected.");
        return false;
    }
    if (!QDir().mkpath(destinationDirectory)) {
        if (error) *error = QStringLiteral("Cannot create Tor core directory: %1").arg(destinationDirectory);
        return false;
    }
    QTemporaryDir staging(QDir(destinationDirectory).filePath(QStringLiteral(".tor-stage-XXXXXX")));
    if (!staging.isValid()) {
        if (error) *error = QStringLiteral("Cannot create a secure Tor staging directory.");
        return false;
    }
    const QString archivePath = staging.filePath(QStringLiteral("tor-expert-bundle.tar.gz"));
    QFile archiveFile(archivePath);
    if (!archiveFile.open(QIODevice::WriteOnly) || archiveFile.write(archive) != archive.size()) {
        if (error) *error = QStringLiteral("Cannot write the downloaded Tor Expert Bundle.");
        return false;
    }
    archiveFile.close();
    QProcess extractor;
    extractor.start(QStringLiteral("tar"), {QStringLiteral("-xzf"), archivePath, QStringLiteral("-C"), staging.path()});
    if (!extractor.waitForStarted(5000) || !extractor.waitForFinished(180000) ||
        extractor.exitStatus() != QProcess::NormalExit || extractor.exitCode() != 0) {
        if (extractor.state() != QProcess::NotRunning) { extractor.kill(); extractor.waitForFinished(); }
        if (error) *error = QStringLiteral("Tor bundle extraction failed. Install the system tar utility and retry: %1")
            .arg(QString::fromLocal8Bit(extractor.readAllStandardError()));
        return false;
    }
    const QString sourceRoot = staging.filePath(QStringLiteral("tor"));
    const QString sourceTor = QDir(sourceRoot).filePath(torExecutableName);
    const QString sourceTransports = QDir(sourceRoot).filePath(QStringLiteral("pluggable_transports"));
    if (!QFileInfo(sourceTor).isFile() || !QFileInfo(sourceTransports).isDir()) {
        if (error) *error = QStringLiteral("The official Tor archive did not contain the expected Tor executable and pluggable-transports directory.");
        return false;
    }
    QProcess version;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
#ifdef Q_OS_WIN
    const QString oldLoaderPath = environment.value(QStringLiteral("PATH"));
    environment.insert(QStringLiteral("PATH"), sourceRoot +
        (oldLoaderPath.isEmpty() ? QString() : QDir::listSeparator() + oldLoaderPath));
#else
    const QString oldLoaderPath = environment.value(QStringLiteral("LD_LIBRARY_PATH"));
    environment.insert(QStringLiteral("LD_LIBRARY_PATH"), sourceRoot +
        (oldLoaderPath.isEmpty() ? QString() : QStringLiteral(":") + oldLoaderPath));
#endif
    version.setProcessEnvironment(environment);
    version.start(sourceTor, {QStringLiteral("--version")});
    if (!version.waitForStarted(5000) || !version.waitForFinished(15000) ||
        version.exitStatus() != QProcess::NormalExit || version.exitCode() != 0) {
        if (version.state() != QProcess::NotRunning) { version.kill(); version.waitForFinished(); }
        if (error) *error = QStringLiteral("The downloaded Tor executable failed its version check: %1")
            .arg(QString::fromLocal8Bit(version.readAllStandardOutput() + version.readAllStandardError()));
        return false;
    }
    const QString versionText = QString::fromLocal8Bit(version.readAllStandardOutput() + version.readAllStandardError()).trimmed();
    const auto copyReplace = [error](const QString& source, const QString& target) {
        const QString temporary = target + QStringLiteral(".new");
        QFile::remove(temporary);
        if (!QFile::copy(source, temporary)) {
            if (error) *error = QStringLiteral("Unable to stage Tor dependency file: %1").arg(QFileInfo(source).fileName());
            return false;
        }
        QFile::remove(target);
        if (!QFile::rename(temporary, target)) {
            QFile::remove(temporary);
            if (error) *error = QStringLiteral("Unable to install Tor dependency file: %1").arg(QFileInfo(target).fileName());
            return false;
        }
        return true;
    };
    QDirIterator runtimeFiles(sourceRoot, QDir::Files | QDir::NoDotAndDotDot);
    bool copiedTor = false;
    while (runtimeFiles.hasNext()) {
        const QString source = runtimeFiles.next();
        const QString name = QFileInfo(source).fileName();
        bool runtimeDependency = name == torExecutableName ||
            name == QStringLiteral("geoip") || name == QStringLiteral("geoip6") ||
            name.startsWith(QStringLiteral("tor-gencert"));
#ifdef Q_OS_WIN
        runtimeDependency = runtimeDependency || name.endsWith(QStringLiteral(".dll"), Qt::CaseInsensitive);
#else
        runtimeDependency = runtimeDependency || name.startsWith(QStringLiteral("lib"));
#endif
        if (runtimeDependency) {
            if (!copyReplace(source, QDir(destinationDirectory).filePath(name))) return false;
            if (name == torExecutableName) copiedTor = true;
        }
    }
    if (!copiedTor) {
        if (error) *error = QStringLiteral("Tor executable was not installed from the staging directory.");
        return false;
    }
    const QString transportDirectory = QDir(destinationDirectory).filePath(QStringLiteral("transports"));
    if (!QDir().mkpath(transportDirectory)) {
        if (error) *error = QStringLiteral("Cannot create the managed Tor transport directory.");
        return false;
    }
    QDirIterator transportFiles(sourceTransports, QDir::Files | QDir::NoDotAndDotDot);
    int transportCount = 0;
    while (transportFiles.hasNext()) {
        const QString source = transportFiles.next();
        const QString target = QDir(transportDirectory).filePath(QFileInfo(source).fileName());
        if (!copyReplace(source, target)) return false;
#ifndef Q_OS_WIN
        QFile::setPermissions(target, QFile::permissions(target) |
            QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther);
#endif
        ++transportCount;
    }
    const QString installedTor = QDir(destinationDirectory).filePath(torExecutableName);
#ifndef Q_OS_WIN
    QFile::setPermissions(installedTor, QFile::permissions(installedTor) |
        QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther);
#endif
    QProcess finalCheck;
    QProcessEnvironment finalEnvironment = QProcessEnvironment::systemEnvironment();
#ifdef Q_OS_WIN
    const QString existing = finalEnvironment.value(QStringLiteral("PATH"));
    finalEnvironment.insert(QStringLiteral("PATH"), destinationDirectory +
        (existing.isEmpty() ? QString() : QDir::listSeparator() + existing));
#else
    const QString existing = finalEnvironment.value(QStringLiteral("LD_LIBRARY_PATH"));
    finalEnvironment.insert(QStringLiteral("LD_LIBRARY_PATH"), destinationDirectory +
        (existing.isEmpty() ? QString() : QStringLiteral(":") + existing));
#endif
    finalCheck.setProcessEnvironment(finalEnvironment);
    finalCheck.start(installedTor, {QStringLiteral("--version")});
    if (!finalCheck.waitForStarted(5000) || !finalCheck.waitForFinished(15000) ||
        finalCheck.exitStatus() != QProcess::NormalExit || finalCheck.exitCode() != 0) {
        if (error) *error = QStringLiteral("Installed Tor failed its post-install version check: %1")
            .arg(QString::fromLocal8Bit(finalCheck.readAllStandardOutput() + finalCheck.readAllStandardError()));
        return false;
    }
    if (installedVersion) *installedVersion = QStringLiteral("Tor Expert Bundle %1 · %2 PT files · %3")
        .arg(bundleVersion).arg(transportCount).arg(versionText);
    return true;
#endif
}

} // namespace coredeck
