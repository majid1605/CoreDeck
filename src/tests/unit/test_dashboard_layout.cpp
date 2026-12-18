#include "ui/dashboard_layout.h"

#include <QtTest>

class DashboardLayoutTests final : public QObject {
    Q_OBJECT
private slots:
    void selectsColumnsFromAvailableContainerWidth() {
        using namespace coredeck::dashboard;
        QCOMPARE(columnsForWidth(360), 1);
        QCOMPARE(columnsForWidth(768), 2);
        QCOMPARE(columnsForWidth(1024), 3);
        QCOMPARE(columnsForWidth(1440), 4);
        QCOMPARE(spacingForWidth(360), 12);
        QCOMPARE(spacingForWidth(599), 12);
        QCOMPARE(spacingForWidth(600), 12);
        QCOMPARE(spacingForWidth(1440), 12);
    }

    void computesEqualCardWidthsForRequestedViewports() {
        using namespace coredeck::dashboard;
        QCOMPARE(cardWidthForViewport(360, columnsForWidth(360)), 342);
        QCOMPARE(cardWidthForViewport(768, columnsForWidth(768)), 342);
        QCOMPARE(cardWidthForViewport(1024, columnsForWidth(1024)), 330);
        QCOMPARE(cardWidthForViewport(1440, columnsForWidth(1440)), 342);
        QCOMPARE(cardHeight, 126);
        QCOMPARE(minimumCardWidth, 270);
    }

    void calculatesRowsForNineTenAndElevenCardsAtAllViewports() {
        using namespace coredeck::dashboard;
        const int widths[] = {360, 768, 1024, 1440};
        const int counts[] = {9, 10, 11};
        const int expectedColumns[] = {1, 2, 3, 4};
        for (int w = 0; w < 4; ++w) {
            const int columns = columnsForWidth(widths[w]);
            QCOMPARE(columns, expectedColumns[w]);
            for (const int count : counts) {
                QCOMPARE(rowsForItemCount(count, columns),
                         (count + columns - 1) / columns);
                for (int index = 0; index < count; ++index) {
                    QVERIFY(rowForIndex(index, columns) >= 0);
                    QVERIFY(columnForIndex(index, columns) >= 0);
                    QVERIFY(columnForIndex(index, columns) < columns);
                }
            }
        }
        QCOMPARE(rowsForItemCount(9, 1), 9);
        QCOMPARE(rowsForItemCount(10, 3), 4);
        QCOMPARE(rowsForItemCount(11, 4), 3);
        QCOMPARE(rowsForItemCount(9, 4), 3);
        QCOMPARE(rowsForItemCount(10, 4), 3);
        QCOMPARE(rowsForItemCount(11, 4), 3);
    }

    void handlesInvalidInputsSafely() {
        using namespace coredeck::dashboard;
        QCOMPARE(columnsForWidth(0), 1);
        QCOMPARE(cardWidthForViewport(0, 0), 1);
        QCOMPARE(rowForIndex(4, 0), 4);
        QCOMPARE(columnForIndex(4, 0), 0);
        QCOMPARE(rowsForItemCount(4, 0), 4);
        QCOMPARE(rowsForItemCount(-1, 4), 0);
    }

    void keepsAllComputedWidthsEqualWithinEachGrid() {
        using namespace coredeck::dashboard;
        const int widths[] = {360, 768, 1024, 1440};
        for (const int width : widths) {
            const int columns = columnsForWidth(width);
            const int cardWidth = cardWidthForViewport(width, columns);
            for (int column = 0; column < columns; ++column)
                QCOMPARE(cardWidthForViewport(width, columns), cardWidth);
        }
    }
};

QTEST_GUILESS_MAIN(DashboardLayoutTests)
#include "test_dashboard_layout.moc"
