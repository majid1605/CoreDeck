#pragma once

#include <QtGlobal>

namespace coredeck::dashboard {

inline constexpr int cardHeight = 280;
inline constexpr int minimumCardWidth = 300;
inline constexpr int maximumCardWidth = 380;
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

inline int rowForIndex(int index, int columns) noexcept {
    return qMax(0, index) / qMax(1, columns);
}

inline int columnForIndex(int index, int columns) noexcept {
    return qMax(0, index) % qMax(1, columns);
}

inline int rowsForItemCount(int itemCount, int columns) noexcept {
    const int count = qMax(0, itemCount);
    const int safeColumns = qMax(1, columns);
    return (count + safeColumns - 1) / safeColumns;
}

} // namespace coredeck::dashboard
