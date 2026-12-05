#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QUrl>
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
