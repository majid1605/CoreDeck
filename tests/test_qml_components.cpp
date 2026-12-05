#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QUrl>
#include <QVariantMap>
#include <memory>
#include <QtTest>

class QmlComponentTests final : public QObject {
    Q_OBJECT

private:
    static QUrl qmlFile(const QString& name) {
        return QUrl::fromLocalFile(QStringLiteral(COREDECK_SOURCE_DIR) +
                                   QStringLiteral("/src/ui/qml/") + name);
    }

private slots:
    void mainWindowQmlParses() {
        QQmlEngine engine;
        QQmlComponent component(&engine, qmlFile(QStringLiteral("Main.qml")));
        QVERIFY2(component.status() == QQmlComponent::Ready,
                 qPrintable(component.errorString()));
    }

    void instanceCardCanBeCreated() {
        QQmlEngine engine;
        QQmlComponent component(&engine, qmlFile(QStringLiteral("InstanceCard.qml")));
        QVERIFY2(component.status() == QQmlComponent::Ready,
                 qPrintable(component.errorString()));

        QObject* object = component.create();
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        delete object;
    }


    void instanceContextMenuTracksRuntimeCapabilities() {
        QQmlEngine engine;
        QQmlComponent component(&engine, qmlFile(QStringLiteral("InstanceContextMenu.qml")));
        QVERIFY2(component.status() == QQmlComponent::Ready,
                 qPrintable(component.errorString()));

        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));

        object->setProperty("instanceData", QVariantMap{
            {QStringLiteral("state"), QStringLiteral("Running")},
            {QStringLiteral("profileId"), QStringLiteral("profile-1")}
        });
        auto* start = object->findChild<QObject*>(QStringLiteral("startInstanceAction"));
        auto* stop = object->findChild<QObject*>(QStringLiteral("stopInstanceAction"));
        auto* edit = object->findChild<QObject*>(QStringLiteral("editInstanceAction"));
        auto* remove = object->findChild<QObject*>(QStringLiteral("removeInstanceAction"));
        auto* addServer = object->findChild<QObject*>(QStringLiteral("addServerAction"));
        QVERIFY(start && stop && edit && remove && addServer);
        QVERIFY(!start->property("enabled").toBool());
        QVERIFY(stop->property("enabled").toBool());
        QVERIFY(!edit->property("enabled").toBool());
        QVERIFY(!remove->property("enabled").toBool());
        QVERIFY(addServer->property("enabled").toBool());

        object->setProperty("instanceData", QVariantMap{
            {QStringLiteral("state"), QStringLiteral("Stopped")}
        });
        QVERIFY(start->property("enabled").toBool());
        QVERIFY(!stop->property("enabled").toBool());
        QVERIFY(edit->property("enabled").toBool());
        QVERIFY(remove->property("enabled").toBool());
        QVERIFY(!addServer->property("enabled").toBool());
    }

    void instanceContextMenuCanBeCreated() {
        QQmlEngine engine;
        QQmlComponent component(&engine, qmlFile(QStringLiteral("InstanceContextMenu.qml")));
        QVERIFY2(component.status() == QQmlComponent::Ready,
                 qPrintable(component.errorString()));

        QObject* object = component.create();
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        delete object;
    }
};

QTEST_MAIN(QmlComponentTests)
#include "test_qml_components.moc"
