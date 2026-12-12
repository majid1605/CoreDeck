#pragma once

#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QtGlobal>

#include <limits>
#include <cmath>

namespace coredeck {

struct SingBoxTrafficSample {
    quint64 upload{0};
    quint64 download{0};
    bool valid{false};
};

[[nodiscard]] inline SingBoxTrafficSample parseSingBoxTrafficSample(const QByteArray& payload) {
    const QJsonDocument document = QJsonDocument::fromJson(payload);
    if (!document.isObject()) return {};
    const QJsonObject object = document.object();
    const QJsonValue upload = object.value(QStringLiteral("up"));
    const QJsonValue download = object.value(QStringLiteral("down"));
    if (!upload.isDouble() || !download.isDouble()) return {};
    const double up = upload.toDouble(-1);
    const double down = download.toDouble(-1);
    if (up < 0 || down < 0 || std::floor(up) != up || std::floor(down) != down ||
        up >= static_cast<double>(std::numeric_limits<qint64>::max()) ||
        down >= static_cast<double>(std::numeric_limits<qint64>::max()))
        return {};
    return {static_cast<quint64>(up), static_cast<quint64>(down), true};
}

} // namespace coredeck
