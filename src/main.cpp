#include "ui/main_window.h"
#include <QApplication>
int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("CoreDeck"));
    QApplication::setOrganizationName(QStringLiteral("CoreDeck"));
    coredeck::MainWindow window;
    window.show();
    return app.exec();
}
