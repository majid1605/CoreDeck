#include "ui/dashboard_layout.h"

#include <QtTest>

class DashboardLayoutTests final : public QObject {
    Q_OBJECT
private slots:
    void selectsResponsiveColumnCount() {
        QCOMPARE(coredeck::dashboard::columnsForWidth(1), 1);
        QCOMPARE(coredeck::dashboard::columnsForWidth(280), 1);
        QCOMPARE(coredeck::dashboard::columnsForWidth(552), 1);
        QCOMPARE(coredeck::dashboard::columnsForWidth(560), 2);
        QCOMPARE(coredeck::dashboard::columnsForWidth(600), 2);
        QCOMPARE(coredeck::dashboard::columnsForWidth(900), 3);
        QCOMPARE(coredeck::dashboard::columnsForWidth(1200), 4);
        QCOMPARE(coredeck::dashboard::columnsForWidth(2400), 4);
    }

    void keepsCardWidthsWithinDefinedBounds() {
        using namespace coredeck::dashboard;
        QCOMPARE(cardWidthForViewport(280, 1), 272);
        QCOMPARE(cardWidthForViewport(320, 1), 312);
        QCOMPARE(cardWidthForViewport(600, 2), 290);
        QCOMPARE(cardWidthForViewport(900, 3), 289);
        QCOMPARE(cardWidthForViewport(1200, 4), 289);
        QCOMPARE(cardWidthForViewport(2400, 4), maximumCardWidth);
    }

    void handlesInvalidColumnCountSafely() {
        QCOMPARE(coredeck::dashboard::cardWidthForViewport(600, 0), 340);
        QCOMPARE(coredeck::dashboard::rowForIndex(4, 0), 4);
        QCOMPARE(coredeck::dashboard::columnForIndex(4, 0), 0);
        QCOMPARE(coredeck::dashboard::rowsForItemCount(4, 0), 4);
    }

    void mapsCardIndexesToResponsiveGridPositions() {
        using namespace coredeck::dashboard;
        QCOMPARE(rowForIndex(0, 3), 0);
        QCOMPARE(columnForIndex(0, 3), 0);
        QCOMPARE(rowForIndex(2, 3), 0);
        QCOMPARE(columnForIndex(2, 3), 2);
        QCOMPARE(rowForIndex(3, 3), 1);
        QCOMPARE(columnForIndex(3, 3), 0);
        QCOMPARE(rowForIndex(8, 4), 2);
        QCOMPARE(columnForIndex(8, 4), 0);
    }

    void calculatesRowsForDifferentInstanceCounts() {
        using namespace coredeck::dashboard;
        QCOMPARE(rowsForItemCount(0, 4), 0);
        QCOMPARE(rowsForItemCount(1, 4), 1);
        QCOMPARE(rowsForItemCount(4, 4), 1);
        QCOMPARE(rowsForItemCount(5, 4), 2);
        QCOMPARE(rowsForItemCount(9, 4), 3);
        QCOMPARE(rowsForItemCount(-1, 4), 0);
    }

    void keepsResponsiveCardGeometryWithinBounds() {
        using namespace coredeck::dashboard;
        for (int width = 270; width <= 2400; width += 7) {
            const int columns = columnsForWidth(width);
            QVERIFY(columns >= 1);
            QVERIFY(columns <= maximumColumns);
            const int cardWidth = cardWidthForViewport(width, columns);
            QVERIFY(cardWidth >= minimumCardWidth);
            QVERIFY(cardWidth <= maximumCardWidth);
        }
    }
};

QTEST_GUILESS_MAIN(DashboardLayoutTests)
#include "test_dashboard_layout.moc"
