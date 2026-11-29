#include "ui/main_window.h"
#include "infrastructure/storage_paths.h"
#include <QApplication>
int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("CoreDeck"));
    QApplication::setOrganizationName(QStringLiteral("CoreDeck"));
    coredeck::StoragePaths::configureSettings();
    coredeck::MainWindow window;
    window.show();
    return app.exec();
}
