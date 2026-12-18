#pragma once

#include <QtGlobal>
#include <cstdint>

namespace coredeck {

struct ProcessStats {
    double cpuPercent{0.0};
    quint64 memoryBytes{0};
    bool valid{false};
};

ProcessStats getProcessStats(qint64 pid);

} // namespace coredeck