#pragma once

#include <QString>
#include <QUuid>
#include <QtGlobal>

namespace coredeck {

// The one application-wide Tor proxy service; deliberately distinct from Instance.
struct TorService {
    QUuid id{QUuid::createUuid()};
    quint16 socksPort{19050};
    quint16 httpPort{19051};
    bool autoStart{false};
    QString optionsJson{QStringLiteral("{}")};
};

} // namespace coredeck
