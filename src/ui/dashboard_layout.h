#pragma once

#include <QtGlobal>

namespace coredeck::dashboard {

inline constexpr int cardHeight = 184;
inline constexpr int minimumCardWidth = 270;
inline constexpr int maximumCardWidth = 340;
inline constexpr int gridSpacing = 12;
inline constexpr int maximumColumns = 4;

inline int columnsForWidth(int width) noexcept {
    constexpr int horizontalMargins = 8;
    const int usableWidth = qMax(1, width - horizontalMargins);
    return qBound(1, (usableWidth + gridSpacing) / (minimumCardWidth + gridSpacing), maximumColumns);
}

inline int cardWidthForViewport(int viewportWidth, int columns) noexcept {
    constexpr int horizontalMargins = 8;
    const int safeColumns = qMax(1, columns);
    const int available = qMax(minimumCardWidth,
        qMax(1, viewportWidth) - gridSpacing * (safeColumns - 1) - horizontalMargins);
    return qBound(minimumCardWidth, available / safeColumns, maximumCardWidth);
}

} // namespace coredeck::dashboard
