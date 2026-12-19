#pragma once
#include "domain/instance.h"
#include <QByteArray>
#include <QUrl>
#include <QString>
namespace coredeck {
struct CoreReleaseAssetInfo {
    QString name;
    QUrl downloadUrl;
    QByteArray sha256;
    qint64 size{0};
};
class CoreReleaseManager final {
public:
    [[nodiscard]] static QString expectedArchiveName(CoreType type,const QString& tag,bool windows,
        const QString& architecture = QStringLiteral("x86_64"));
    [[nodiscard]] static bool selectReleaseAsset(const QByteArray& metadata,CoreType type,bool windows,
        QString* tag,CoreReleaseAssetInfo* asset,QString* error,
        const QString& architecture = QStringLiteral("x86_64"));
    [[nodiscard]] static bool installLatest(CoreType type,
        const QString& destinationDirectory,QString* installedVersion,QString* error);
    [[nodiscard]] static QString expectedSingBoxLxArchiveName(const QString& tag, bool windows,
        const QString& architecture = QStringLiteral("x86_64"));
    [[nodiscard]] static bool selectSingBoxLxReleaseAsset(const QByteArray& metadata, bool windows,
        QString* tag, CoreReleaseAssetInfo* asset, QString* error,
        const QString& architecture = QStringLiteral("x86_64"));
    [[nodiscard]] static bool installLatestSingBoxLx(
        const QString& destinationDirectory, QString* installedVersion, QString* error);
    [[nodiscard]] static bool installTorExpertBundle(const QString& destinationDirectory,
        QString* installedVersion, QString* error);
};
} // namespace coredeck
