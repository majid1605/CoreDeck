#pragma once

#include <QJsonObject>
#include <QJsonArray>
#include <QString>
#include <QStringList>
#include <QVector>

namespace coredeck {

struct DnsPolicyResult {
    bool ok{false};
    QJsonObject singBox;
    QJsonObject xray;
    QString error;
    QString xrayError;
    QString singBoxError;
};

class DnsPolicy final {
public:
    // Version 1 accepts legacy {"servers":["1.1.1.1"]} and the structured
    // CoreDeck schema documented in docs/networking/DNS_POLICY.md.
    [[nodiscard]] static DnsPolicyResult build(const QString& json);
};

} // namespace coredeck
