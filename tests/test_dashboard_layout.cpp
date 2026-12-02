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
        QCOMPARE(cardWidthForViewport(280, 1), 270);
        QCOMPARE(cardWidthForViewport(320, 1), 312);
        QCOMPARE(cardWidthForViewport(600, 2), 290);
        QCOMPARE(cardWidthForViewport(900, 3), 289);
        QCOMPARE(cardWidthForViewport(1200, 4), 289);
        QCOMPARE(cardWidthForViewport(2400, 4), maximumCardWidth);
    }

    void handlesInvalidColumnCountSafely() {
        QCOMPARE(coredeck::dashboard::cardWidthForViewport(600, 0), 340);
    }
};

QTEST_GUILESS_MAIN(DashboardLayoutTests)
#include "test_dashboard_layout.moc"
