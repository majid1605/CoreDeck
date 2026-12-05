#include "ui/main_window.h"
#include "infrastructure/storage_paths.h"
#include <QApplication>
#include <QDebug>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QUrl>
#include <QWindow>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("CoreDeck"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setOrganizationName(QStringLiteral("CoreDeck"));
    coredeck::StoragePaths::configureSettings();

    coredeck::MainWindow backend;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("coreDeck"), &backend);
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/CoreDeck/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        qCritical() << "CoreDeck QML interface failed to load.";
        return 1;
    }

    auto* window = qobject_cast<QWindow*>(engine.rootObjects().constFirst());
    if (!window) {
        qCritical() << "CoreDeck QML root is not a top-level window.";
        return 1;
    }
    backend.setQmlWindow(window);
    return app.exec();
}
