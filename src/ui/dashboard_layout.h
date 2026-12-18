#pragma once

#include <QtGlobal>

namespace coredeck::dashboard {

inline constexpr int cardHeight = 252;
inline constexpr int minimumCardWidth = 270;
inline constexpr int maximumCardWidth = 342;
inline constexpr int maximumColumns = 4;
inline constexpr int gridSpacing = 12;
inline int spacingForWidth(int) noexcept {
    return gridSpacing;
}

inline int columnsForWidth(int width) noexcept {
    const int safeWidth = qMax(1, width);
    return qBound(1, (safeWidth + gridSpacing) / (minimumCardWidth + gridSpacing), maximumColumns);
}

inline int cardWidthForViewport(int viewportWidth, int columns) noexcept {
    const int safeColumns = qMax(1, columns);
    const int available = qMax(1, viewportWidth) - gridSpacing * (safeColumns - 1);
    return qBound(1, available / safeColumns, maximumCardWidth);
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
