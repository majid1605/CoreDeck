#include "ui/main_window.h"
#include "infrastructure/storage_paths.h"
#include <QApplication>
#include <QDebug>
#include <QQmlContext>
#include <QQuickView>
#include <QUrl>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("CoreDeck"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setOrganizationName(QStringLiteral("CoreDeck"));
    coredeck::StoragePaths::configureSettings();

    coredeck::MainWindow backend;
    QQuickView view;
    backend.setQmlWindow(&view);
    view.setTitle(QStringLiteral("CoreDeck — Multi-Instance Proxy Manager"));
    view.setFlags(Qt::Window | Qt::FramelessWindowHint);
    view.setMinimumSize(QSize(1100, 700));
    view.resize(1440, 900);
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.rootContext()->setContextProperty(QStringLiteral("coreDeck"), &backend);
    view.setSource(QUrl(QStringLiteral("qrc:/qt/qml/CoreDeck/Main.qml")));
    if (view.status() == QQuickView::Error) {
        qCritical() << "CoreDeck QML interface failed to load:" << view.errors();
        return 1;
    }
    QObject::connect(&view, &QQuickView::statusChanged, &view, [&view](QQuickView::Status status) {
        if (status == QQuickView::Error) {
            qCritical() << "CoreDeck QML interface failed:" << view.errors();
            QCoreApplication::quit();
        }
    });
    view.show();
    return app.exec();
}
