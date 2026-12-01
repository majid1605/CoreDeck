#pragma once
#include "domain/instance.h"
#include <QByteArray>
#include <QUrl>
#include <QString>
class QWidget;
namespace coredeck {
struct CoreReleaseAssetInfo {
    QString name;
    QUrl downloadUrl;
    QByteArray sha256;
    qint64 size{0};
};
class CoreReleaseManager final {
public:
    [[nodiscard]] static QString expectedArchiveName(CoreType type,const QString& tag,bool windows);
    [[nodiscard]] static bool selectReleaseAsset(const QByteArray& metadata,CoreType type,bool windows,
        QString* tag,CoreReleaseAssetInfo* asset,QString* error);
    [[nodiscard]] static bool installLatest(QWidget* parent, CoreType type,
        const QString& destinationDirectory,QString* installedVersion,QString* error);
};
} // namespace coredeck
