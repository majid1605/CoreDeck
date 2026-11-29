#pragma once
#include "domain/instance.h"
#include <optional>

namespace coredeck {
struct PortPair {
    quint16 socks{0};
    quint16 http{0};
    quint16 api{0};
};
class PortAllocator final {
public:
    [[nodiscard]] std::optional<PortPair> findAvailable(
        const QList<Instance>& instances, quint16 firstCandidate = 10808) const;
};
} // namespace coredeck
