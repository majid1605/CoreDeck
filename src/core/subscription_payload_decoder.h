#pragma once
#include <QByteArray>
#include <QString>
namespace coredeck {
class SubscriptionPayloadDecoder final {
public:
    // Accepts plain newline-delimited share links and common padded/unpadded
    // standard or URL-safe Base64 subscription responses.
    [[nodiscard]] static QString decode(const QByteArray& payload);
};
} // namespace coredeck
