#include "ui/application_controller.h"
#include "version.h"
#include "ui/language_manager.h"
#include "ui/json_syntax_highlighter.h"
#include "infrastructure/storage_paths.h"
#include "ui/filereader.h"
#include <QSettings>
#include <QDebug>
#include <QQuickStyle>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlEngine>
#include <QUrl>
#include <QWindow>
#ifdef Q_OS_UNIX
#include <sys/stat.h>
#endif

// Explicitly register the QML module
void qml_register_types_CoreDeck();

int main(int argc, char* argv[]) {
#ifdef Q_OS_UNIX
    // Keep databases, temporary Core configs and logs private by default.
    ::umask(0077);
#endif
    qInfo() << "CoreDeck starting";
    QGuiApplication app(argc, argv);
    qInfo() << "QGuiApplication created";
    QCoreApplication::setApplicationName(QStringLiteral("CoreDeck"));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(coredeck::kProjectVersion));
    QCoreApplication::setOrganizationName(QStringLiteral("CoreDeck"));
    coredeck::StoragePaths::configureSettings();
    qDebug() << "StoragePaths configured";

    // Register the QML module explicitly
    qml_register_types_CoreDeck();
    qmlRegisterType<JsonSyntaxHighlighter>("CoreDeck", 1, 0, "JsonSyntaxHighlighter");
    qInfo() << "QML module registered";

    QQuickStyle::setStyle("Basic");
    app.setQuitOnLastWindowClosed(false);
    coredeck::ApplicationController controller;
    FileReader fileReader;
    LanguageManager languageManager;
    languageManager.setLanguage(fileReader.value(QStringLiteral("language"), QStringLiteral("system")));
    qInfo() << "ApplicationController created";

    QQmlApplicationEngine engine;
    qInfo() << "QQmlApplicationEngine created";
    engine.rootContext()->setContextProperty(QStringLiteral("coreDeck"), &controller);
    qInfo() << "Context property set";

    engine.rootContext()->setContextProperty("fileReader", &fileReader);
    engine.rootContext()->setContextProperty("languageManager", &languageManager);
    // QML qsTr() bindings are not guaranteed to refresh just because a
    // translator was installed. Re-evaluate them whenever the language changes.
    QObject::connect(&languageManager, &LanguageManager::languageChanged,
                     &engine, &QQmlApplicationEngine::retranslate);
    const QUrl url(QStringLiteral("qrc:/CoreDeck/ui/qml/Main.qml"));
    qInfo() << "Loading QML from:" << url;
    engine.load(url);
    qInfo() << "Engine load returned, root objects count:" << engine.rootObjects().size();

    if (engine.rootObjects().isEmpty()) {
        qCritical() << "CoreDeck QML interface failed to load.";
        return 1;
    }

    for (auto obj : engine.rootObjects()) {
        qInfo() << "Root object:" << obj->metaObject()->className();
    }

    auto* window = qobject_cast<QWindow*>(engine.rootObjects().constFirst());
    if (!window) {
        qCritical() << "CoreDeck QML root is not a top-level window.";
        return 1;
    }

    qInfo() << "Starting event loop";
    const int code = app.exec();
    if (QSettings().value("deck/systemProxyPort", 0).toInt() > 0) fileReader.setSystemProxy(0);
    return code;
}