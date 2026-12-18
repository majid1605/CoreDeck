#pragma once
#include "domain/profile.h"
#include <QList>
#include <optional>

namespace coredeck {
struct ShareLinkParseResult {
    std::optional<Server> server;
    QString error;
};
class ShareLinkParser final {
public:
    [[nodiscard]] ShareLinkParseResult parse(const QString& link, const QUuid& profileId) const;
    [[nodiscard]] QList<ShareLinkParseResult> parseMany(const QString& text, const QUuid& profileId) const;
private:
    [[nodiscard]] ShareLinkParseResult parseVmess(const QString& payload, const QUuid& profileId) const;
    [[nodiscard]] ShareLinkParseResult parseShadowsocks(const QString& payload, const QUuid& profileId) const;
};
} // namespace coredeck
