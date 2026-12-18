#pragma once

#include <QtGlobal>

namespace coredeck::dashboard {

inline constexpr int cardHeight = 136;
inline constexpr int minimumCardWidth = 220;
inline constexpr int gridSpacing = 16;
inline constexpr int compactGridSpacing = 12;

inline int spacingForWidth(int width) noexcept {
    return width < 600 ? compactGridSpacing : gridSpacing;
}

inline int columnsForWidth(int width) noexcept {
    const int safeWidth = qMax(1, width);
    const int spacing = spacingForWidth(safeWidth);
    return qBound(1, (safeWidth + spacing) / (minimumCardWidth + spacing), 5);
}

inline int cardWidthForViewport(int viewportWidth, int columns) noexcept {
    const int safeColumns = qMax(1, columns);
    const int spacing = spacingForWidth(viewportWidth);
    const int available = qMax(1, viewportWidth) - spacing * (safeColumns - 1);
    return qMax(1, available / safeColumns);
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
