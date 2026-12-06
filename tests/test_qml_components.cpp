#include <QGuiApplication>
#include <QFile>
#include <QVector>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QUrl>
#include <QVariantMap>
#include <QRegularExpression>
#include <memory>
#include <QtTest>

class QmlComponentTests final : public QObject {
    Q_OBJECT

private:
    static QUrl qmlFile(const QString& name) {
        return QUrl::fromLocalFile(QStringLiteral(COREDECK_SOURCE_DIR) +
                                   QStringLiteral("/src/ui/qml/") + name);
    }


    static QVector<QVector<int>> pageParentStacks(const QString& source, bool* balanced) {
        enum class State { Code, String, LineComment, BlockComment };
        State state = State::Code;
        QChar quote;
        bool escaped = false;
        bool ok = true;
        int line = 1;
        QString lineText;
        QVector<int> stack;
        QVector<QVector<int>> parents;

        for (qsizetype i = 0; i < source.size(); ++i) {
            const QChar ch = source.at(i);
            const QChar next = i + 1 < source.size() ? source.at(i + 1) : QChar();

            if (ch == QLatin1Char('\n')) {
                if (lineText.contains(QStringLiteral("visible: pageName ==="))) {
                    QVector<int> parent = stack;
                    if (!parent.isEmpty()) parent.removeLast();
                    parents.append(parent);
                }
                lineText.clear();
                ++line;
                if (state == State::LineComment) state = State::Code;
                continue;
            }
            lineText.append(ch);

            if (state == State::LineComment) continue;
            if (state == State::BlockComment) {
                if (ch == QLatin1Char('*') && next == QLatin1Char('/')) {
                    state = State::Code;
                    lineText.append(next);
                    ++i;
                }
                continue;
            }
            if (state == State::String) {
                if (escaped) { escaped = false; continue; }
                if (ch == QLatin1Char('\\')) { escaped = true; continue; }
                if (ch == quote) state = State::Code;
                continue;
            }
            if (ch == QLatin1Char('/') && next == QLatin1Char('/')) {
                state = State::LineComment;
                lineText.append(next);
                ++i;
                continue;
            }
            if (ch == QLatin1Char('/') && next == QLatin1Char('*')) {
                state = State::BlockComment;
                lineText.append(next);
                ++i;
                continue;
            }
            if (ch == QLatin1Char('"') || ch == QLatin1Char('\'')) {
                state = State::String;
                quote = ch;
                continue;
            }
            if (ch == QLatin1Char('{')) stack.append(line);
            if (ch == QLatin1Char('}')) {
                if (stack.isEmpty()) ok = false;
                else stack.removeLast();
            }
        }

        if (lineText.contains(QStringLiteral("visible: pageName ==="))) {
            QVector<int> parent = stack;
            if (!parent.isEmpty()) parent.removeLast();
            parents.append(parent);
        }
        if (!stack.isEmpty()) ok = false;
        if (balanced) *balanced = ok;
        return parents;
    }

private slots:
    void mainPageRootsShareContentContainer() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        bool balanced = false;
        const auto parents = pageParentStacks(QString::fromUtf8(file.readAll()), &balanced);
        QVERIFY2(balanced, "Main.qml contains unmatched layout braces");
        QCOMPARE(parents.size(), 9);
        QVERIFY(!parents.isEmpty());
        for (int i = 1; i < parents.size(); ++i)
            QVERIFY2(parents.at(i) == parents.first(),
                     "All top-level pages must be siblings in the same content container");
    }

    void mainWindowQmlParses() {
        QQmlEngine engine;
        QQmlComponent component(&engine, qmlFile(QStringLiteral("Main.qml")));
        QVERIFY2(component.status() == QQmlComponent::Ready,
                 qPrintable(component.errorString()));
    }

    void sidebarNavItemCanBeCreated() {
        QQmlEngine engine;
        QQmlComponent component(&engine, qmlFile(QStringLiteral("SidebarNavItem.qml")));
        QVERIFY2(component.status() == QQmlComponent::Ready, qPrintable(component.errorString()));
        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        object->setProperty("label", QStringLiteral("Dashboard"));
        object->setProperty("active", true);
        QCOMPARE(object->property("label").toString(), QStringLiteral("Dashboard"));
        QVERIFY(object->property("active").toBool());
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

    void customMenusUseDedicatedWindowMenuLayer() {
        QFile mainFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(mainFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString mainSource = QString::fromUtf8(mainFile.readAll());
        QVERIFY(mainSource.contains(QStringLiteral("function popupContextMenu(menu, anchorItem, x, y)")));
        QVERIFY(mainSource.contains(QStringLiteral("menu.openAt(anchorItem, x, y)")));
        QVERIFY(!mainSource.contains(QStringLiteral("mapToItem(contentRoot")));
        const QRegularExpression stockMenuType(QStringLiteral("\\b(?:Menu|MenuItem|MenuSeparator)\\s*\\{"));
        QVERIFY(!stockMenuType.match(mainSource).hasMatch());
        QVERIFY(!mainSource.contains(QStringLiteral("popupType: Popup.Window")));
        QVERIFY(mainSource.startsWith(QStringLiteral("import QtQuick\nimport QtQuick.Controls\nimport QtQuick.Layouts\nimport QtQuick.Dialogs\n\nApplicationWindow {")));
        QVERIFY(mainSource.contains(QStringLiteral("id: contentRoot")));
        QVERIFY(mainSource.contains(QStringLiteral("id: windowPopupLayer")));
        QVERIFY(mainSource.contains(QStringLiteral("popupLayer: windowPopupLayer")));
        QVERIFY(mainSource.contains(QStringLiteral("LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft")));

        QFile instanceMenuFile(QStringLiteral(COREDECK_SOURCE_DIR) +
                               QStringLiteral("/src/ui/qml/InstanceContextMenu.qml"));
        QVERIFY(instanceMenuFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString instanceMenuSource = QString::fromUtf8(instanceMenuFile.readAll());
        QVERIFY(!instanceMenuSource.contains(QStringLiteral("popupType: Popup.Window")));

        QFile sharedMenuFile(QStringLiteral(COREDECK_SOURCE_DIR) +
                             QStringLiteral("/src/ui/qml/CoreDeckMenu.qml"));
        QVERIFY(sharedMenuFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString sharedMenuSource = QString::fromUtf8(sharedMenuFile.readAll());
        QVERIFY(sharedMenuSource.contains(QStringLiteral("function openAt(item, localX, localY)")));
        QVERIFY(sharedMenuSource.contains(QStringLiteral("parent: popupLayer")));
        QVERIFY(!sharedMenuSource.contains(QStringLiteral("Popup")));
        QVERIFY(!sharedMenuSource.contains(QStringLiteral("Overlay.overlay")));
        QVERIFY(sharedMenuSource.contains(QStringLiteral("popupLayer.openMenuCount += 1")));
    }

    void applicationUsesQmlApplicationWindowRoot() {
        QFile qmlFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(qmlFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString qmlSource = QString::fromUtf8(qmlFile.readAll());
        QVERIFY(qmlSource.startsWith(QStringLiteral("import QtQuick\nimport QtQuick.Controls\nimport QtQuick.Layouts\nimport QtQuick.Dialogs\n\nApplicationWindow {")));
        QVERIFY(qmlSource.contains(QStringLiteral("visible: true")));
        QVERIFY(qmlSource.contains(QStringLiteral("id: contentRoot")));
        QVERIFY(qmlSource.contains(QStringLiteral("menu.openAt(anchorItem, x, y)")));
        QVERIFY(qmlSource.contains(QStringLiteral("parent: Overlay.overlay")));
        QVERIFY(qmlSource.contains(QStringLiteral("window.popupContextMenu(serverMenu, serverMouse, mouse.x, mouse.y)")));
        QVERIFY(!qmlSource.contains(QStringLiteral("mapToItem(contentRoot")));
        const QRegularExpression stockMenuType(QStringLiteral("\\b(?:Menu|MenuItem|MenuSeparator)\\s*\\{"));
        QVERIFY(!stockMenuType.match(qmlSource).hasMatch());

        QFile cppFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/main.cpp"));
        QVERIFY(cppFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString cppSource = QString::fromUtf8(cppFile.readAll());
        QVERIFY(cppSource.contains(QStringLiteral("QQmlApplicationEngine engine")));
        QVERIFY(cppSource.contains(QStringLiteral("qobject_cast<QWindow*>")));
        QVERIFY(!cppSource.contains(QStringLiteral("QQuickView")));
    }

    void instanceCardExposesSeparateTunnelAndSpeedTests() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/InstanceCard.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("signal testRequested()")));
        QVERIFY(source.contains(QStringLiteral("signal speedTestRequested()")));
        QVERIFY(source.contains(QStringLiteral("text: \"Test tunnel\"")));
        QVERIFY(source.contains(QStringLiteral("text: \"Speed test\"")));
        QVERIFY(source.contains(QStringLiteral("root.instanceData.testMessage")));
        QFile mainFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(mainFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString mainSource = QString::fromUtf8(mainFile.readAll());
        QVERIFY(mainSource.contains(QStringLiteral("onTestRequested: coreDeck.testInstanceFromUi(instanceData.id)")));
        QVERIFY(mainSource.contains(QStringLiteral("onSpeedTestRequested: coreDeck.speedTestFromUi(instanceData.id)")));
        QVERIFY(!mainSource.contains(QStringLiteral("onTestRequested: coreDeck.testServerFromUi")));
        QFile backendFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/main_window.cpp"));
        QVERIFY(backendFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString backendSource = QString::fromUtf8(backendFile.readAll());
        QVERIFY(backendSource.contains(QStringLiteral("latencyResults_.value(server.id,server.tcpTestResult)")));
        QVERIFY(backendSource.contains(QStringLiteral("void MainWindow::testInstanceFromUi")));
        QVERIFY(backendSource.contains(QStringLiteral("void MainWindow::speedTestFromUi")));
        QVERIFY(backendSource.contains(QStringLiteral("QNetworkProxy::Socks5Proxy")));
        QVERIFY(backendSource.contains(QStringLiteral("emit uiDataChanged();")));
    }

    void serverTestsExposeIndependentModesAndMetricSorting() {
        QFile qmlFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(qmlFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString qml = QString::fromUtf8(qmlFile.readAll());
        QVERIFY(qml.contains(QStringLiteral("testProfileFromUi(coreDeck.selectedProfileId, \"tcp\")")));
        QVERIFY(qml.contains(QStringLiteral("testProfileFromUi(coreDeck.selectedProfileId, \"real\")")));
        QVERIFY(qml.contains(QStringLiteral("testProfileFromUi(coreDeck.selectedProfileId, \"speed\")")));
        QVERIFY(qml.contains(QStringLiteral("testServerFromUi(coreDeck.selectedProfileId, modelData.id, \"tcp\")")));
        QVERIFY(qml.contains(QStringLiteral("testServerFromUi(coreDeck.selectedProfileId, modelData.id, \"real\")")));
        QVERIFY(qml.contains(QStringLiteral("testServerFromUi(coreDeck.selectedProfileId, modelData.id, \"speed\")")));
        QVERIFY(qml.contains(QStringLiteral("function visibleProfileServers()")));
        QVERIFY(qml.contains(QStringLiteral("Download speed")));
        QVERIFY(qml.contains(QStringLiteral("Real delay")));

        QFile backendFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/main_window.cpp"));
        QVERIFY(backendFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString backend = QString::fromUtf8(backendFile.readAll());
        QVERIFY(backend.contains(QStringLiteral("maxConcurrentTcpTests=32")));
        QVERIFY(backend.contains(QStringLiteral("probe->start(server.address,server.port,2000)")));
        QVERIFY(backend.contains(QStringLiteral("realLatencyMs_.insert(id,static_cast<qint64>(metric))")));
        QVERIFY(backend.contains(QStringLiteral("downloadSpeedsMbps_.insert(id,metric)")));
        QVERIFY(backend.contains(QStringLiteral("requestSucceeded")));
    }

    void addServerWizardOffersVisualProxyChainBuilder() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) +
                   QStringLiteral("/src/ui/qml/ServerEditorDialog.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());

        QVERIFY(source.contains(QStringLiteral("name: \"Visual Chain\"")));
        QVERIFY(source.contains(QStringLiteral("type: \"chain\"")));
        QVERIFY(source.contains(QStringLiteral("function addSelectedHop()")));
        QVERIFY(source.contains(QStringLiteral("function moveHop(index, offset)")));
        QVERIFY(source.contains(QStringLiteral("root.chainType ? \"VISUAL PROXY CHAIN · FIRST HOP → EXIT\"")));
        QVERIFY(source.contains(QStringLiteral("root.chainType ? \"VISUAL ROUTE PREVIEW\"")));
        QVERIFY(source.contains(QStringLiteral("text: \"DEVICE\"")));
        QVERIFY(source.contains(QStringLiteral("coreDeck.saveChainFromUi(chainNameField.text, root.selectedHops, root.editingServerId)")));
        QVERIFY(source.contains(QStringLiteral("root.selectedHops.length >= 2")));
    }

    void coreDeckMenuCanBeCreated() {
        QQmlEngine engine;
        QQmlComponent component(&engine, qmlFile(QStringLiteral("CoreDeckMenu.qml")));
        QVERIFY2(component.status() == QQmlComponent::Ready, qPrintable(component.errorString()));
        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        QCOMPARE(object->property("implicitWidth").toInt(), 236);
    }

    void customMenuOpensAtMappedPointerCoordinates() {
        QQmlEngine engine;
        QQmlComponent layerComponent(&engine);
        layerComponent.setData(
            QByteArrayLiteral(
                "import QtQuick\n"
                "Item {\n"
                "    objectName: 'layer'\n"
                "    width: 800\n"
                "    height: 600\n"
                "    property int openMenuCount: 0\n"
                "    Item {\n"
                "        objectName: 'scaledContent'\n"
                "        x: 40\n"
                "        y: 30\n"
                "        width: 500\n"
                "        height: 400\n"
                "        transform: Scale { origin.x: 0; origin.y: 0; xScale: 1.5; yScale: 1.5 }\n"
                "        Item {\n"
                "            objectName: 'anchor'\n"
                "            x: 100\n"
                "            y: 120\n"
                "            width: 40\n"
                "            height: 20\n"
                "        }\n"
                "    }\n"
                "}\n"),
            QUrl());
        std::unique_ptr<QObject> layerObject(layerComponent.create());
        QVERIFY2(layerObject != nullptr, qPrintable(layerComponent.errorString()));
        auto* layer = qobject_cast<QQuickItem*>(layerObject.get());
        QVERIFY(layer);
        auto* anchor = layer->findChild<QQuickItem*>(QStringLiteral("anchor"));
        QVERIFY(anchor);

        QQmlComponent menuComponent(&engine, qmlFile(QStringLiteral("CoreDeckMenu.qml")));
        QVERIFY2(menuComponent.status() == QQmlComponent::Ready,
                 qPrintable(menuComponent.errorString()));
        std::unique_ptr<QObject> menu(menuComponent.create());
        QVERIFY2(menu != nullptr, qPrintable(menuComponent.errorString()));
        menu->setProperty("popupLayer", QVariant::fromValue(static_cast<QObject*>(layer)));

        const bool invoked = QMetaObject::invokeMethod(
            menu.get(), "openAt", Qt::DirectConnection,
            Q_ARG(QVariant, QVariant::fromValue(static_cast<QObject*>(anchor))),
            Q_ARG(QVariant, QVariant(10)),
            Q_ARG(QVariant, QVariant(5)));
        QVERIFY(invoked);
        QCOMPARE(menu->property("x").toInt(), 205);
        QCOMPARE(menu->property("y").toInt(), 218);
        QVERIFY(menu->property("visible").toBool());
        QCOMPARE(layer->property("openMenuCount").toInt(), 1);
        auto* menuItem = qobject_cast<QQuickItem*>(menu.get());
        QVERIFY(menuItem);
        QCOMPARE(menuItem->parentItem(), layer);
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

    void customMenuPrimitivesCanBeCreated() {
        QQmlEngine engine;
        for (const QString& name : {QStringLiteral("CoreDeckMenuItem.qml"),
                                    QStringLiteral("CoreDeckMenuSeparator.qml"),
                                    QStringLiteral("CoreDeckSubmenu.qml")}) {
            QQmlComponent component(&engine, qmlFile(name));
            QVERIFY2(component.status() == QQmlComponent::Ready,
                     qPrintable(name + QStringLiteral(": ") + component.errorString()));
            std::unique_ptr<QObject> object(component.create());
            QVERIFY2(object != nullptr,
                     qPrintable(name + QStringLiteral(": ") + component.errorString()));
        }
    }

    void appearanceStacksPreviewBelowControlsOnNarrowViewports() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("columns: narrowLayout ? 1 : 2")));
        QVERIFY(source.contains(QStringLiteral("Layout.preferredHeight: parent.narrowLayout ? 560 : -1")));
    }

    void trafficMonitorStacksPanelsOnNarrowViewports() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("property bool narrowLayout: width < 900")));
        QVERIFY(source.contains(QStringLiteral("Layout.preferredHeight: narrowLayout ? 470 : Math.max(150, Math.min(230, window.height * 0.26))")));
        QVERIFY(source.contains(QStringLiteral("Layout.preferredHeight: parent.narrowLayout ? 280 : -1")));
    }

    void configEditorUsesResponsiveColumnBreakpoints() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("property int layoutColumns: width < 760 ? 1 : (width < 1100 ? 2 : 3)")));
        QVERIFY(source.contains(QStringLiteral("Layout.columnSpan: parent.layoutColumns === 2 ? 2 : 1")));
        QVERIFY(source.contains(QStringLiteral("Layout.preferredHeight: parent.layoutColumns === 3 ? -1 : 520")));
    }

    void settingsPageStacksNavigationOnNarrowViewports() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("property bool narrowLayout: width < 760")));
        QVERIFY(source.contains(QStringLiteral("Layout.preferredWidth: parent.narrowLayout ? parent.width : 210")));
        QVERIFY(source.contains(QStringLiteral("Layout.preferredHeight: parent.narrowLayout ? 560 : -1")));
    }

    void instancesPageStacksItsEditorBelowNarrowViewports() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("property bool narrowLayout: width < 760")));
        QVERIFY(source.contains(QStringLiteral("columns: narrowLayout ? 1 : 2")));
        QVERIFY(source.contains(QStringLiteral("Layout.preferredHeight: parent.narrowLayout ? 620 : -1")));
    }

    void profileWorkspaceUsesAssignedInstanceAndSubscriptionSources() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("function profileInstance(profileId)")));
        QVERIFY(source.contains(QStringLiteral("window.profileInstance(coreDeck.selectedProfileId)")));
        QVERIFY(source.contains(QStringLiteral("visible: coreDeck.selectedProfileSubscriptions.length > 0")));
        QVERIFY(source.contains(QStringLiteral("No subscription sources are configured for this Profile.")));
        QVERIFY(!source.contains(QStringLiteral("visible: window.liveConnections.length > 0")));
    }

    void appearanceTokensCoverAllDarkPresetsAndAccents() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("readonly property bool navyTheme")));
        QVERIFY(source.contains(QStringLiteral("readonly property bool oledTheme")));
        QVERIFY(source.contains(QStringLiteral("navyTheme ? \"#0F1A2B\"")));
        QVERIFY(source.contains(QStringLiteral("oledTheme ? \"#000000\"")));
        QVERIFY(source.contains(QStringLiteral("if (coreDeck.currentAccent === \"teal\") return lightTheme ? \"#0E8577\" : \"#72D9CD\"")));
        QVERIFY(source.contains(QStringLiteral("property color accentSoft")));
    }

    void appearancePreviewUsesDesignTokenSurfaces() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("name:\"Graphite\",value:\"graphite\",bg:\"#0B0E13\",surface:\"#12161D\"")));
        QVERIFY(source.contains(QStringLiteral("bg:\"#0F1A2B\",surface:\"#18263F\"")));
        QVERIFY(source.contains(QStringLiteral("modelData.value === \"paper-light\" && pendingTheme === \"light\"")));
    }

    void appearanceControlsAreBackedByPersistedSettings() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("uiScaleFactor")));
        QVERIFY(source.contains(QStringLiteral("coreDeck.setAppearancePreferenceFromUi(\"density\"")));
        QVERIFY(source.contains(QStringLiteral("coreDeck.setAppearancePreferenceFromUi(\"uiFont\"")));
        QVERIFY(source.contains(QStringLiteral("coreDeck.setAppearancePreferenceFromUi(\"codeFont\"")));
        QVERIFY(source.contains(QStringLiteral("coreDeck.setAppearancePreferenceFromUi(\"cornerRadius\"")));
        QVERIFY(source.contains(QStringLiteral("coreDeck.setAppearancePreferenceFromUi(\"uiScale\"")));
    }

    void appearanceSupportsThemeImportAndExport() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("function themeTokensJson()")));
        QVERIFY(source.contains(QStringLiteral("themeExportFileDialog")));
        QVERIFY(source.contains(QStringLiteral("themeImportFileDialog")));
        QVERIFY(source.contains(QStringLiteral("coreDeck.importThemeFromFile(selectedFile.toString())")));
        QVERIFY(source.contains(QStringLiteral("coreDeck.saveTextFileFromUi(window.themeTokensJson(), selectedFile.toString())")));
    }

    void appearancePreferencesAreValidatedAndPersistedInBackend() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/main_window.cpp"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("bool MainWindow::setAppearancePreferenceFromUi")));
        QVERIFY(source.contains(QStringLiteral("ui/cornerRadius")));
        QVERIFY(source.contains(QStringLiteral("ui/scale")));
        QVERIFY(source.contains(QStringLiteral("QFontDatabase::systemFont")));
    }

    void instanceCardShowsLiveUptime() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/InstanceCard.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("root.instanceData.uptime")));
        QVERIFY(source.contains(QStringLiteral("Layout.preferredHeight: 48")));
    }

    void subscriptionServersRemainReadOnlyButSelectableAndTestable() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("Accessible.name: \"Test subscription server\"")));
        QVERIFY(source.contains(QStringLiteral("coreDeck.selectServerForInstanceFromUi(coreDeck.selectedInstanceId, modelData.id)")));
        QVERIFY(source.contains(QStringLiteral("modelData.transportSecurity")));
    }

    void profileServerRowsSupportSelectionAndDoubleClickEdit() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("coreDeck.selectServerForInstanceFromUi(coreDeck.selectedInstanceId, modelData.id)")));
        QVERIFY(source.contains(QStringLiteral("onDoubleClicked:")));
        QVERIFY(source.contains(QStringLiteral("serverEditorDialog.openForEdit(coreDeck.serverEditorData(coreDeck.selectedProfileId, modelData.id))")));
    }

    void profileInstanceStatusUsesRunningWarningAndFailureTokens() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("function instanceStateColor(state)")));
        QVERIFY(source.contains(QStringLiteral("if (state === \"Starting\" || state === \"Stopping\") return warn")));
        QVERIFY(source.contains(QStringLiteral("if (state === \"Failed\") return danger")));
        QVERIFY(source.contains(QStringLiteral("window.instanceStateSoftColor(profileInstance(modelData.id).state)")));
    }

    void profileServersShowDialerRoutesAndProtocolColours() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("function protocolAccent(protocolName)")));
        QVERIFY(source.contains(QStringLiteral("modelData.dialerRoute")));
        QVERIFY(source.contains(QStringLiteral("window.protocolAccent(modelData.protocol)")));
    }

    void settingsExposesUpdatesAndAppearanceNavigation() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("visible: settingsSection === \"Updates\"")));
        QVERIFY(source.contains(QStringLiteral("coreDeck.openReleasesFromUi()")));
        QVERIFY(source.contains(QStringLiteral("text: \"Appearance →\"")));
        QVERIFY(source.contains(QStringLiteral("coreDeck.openPageFromUi(9)")));
    }

    void instanceCardDisplaysConfiguredServerEndpoint() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/InstanceCard.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("text: \"ENDPOINT\"")));
        QVERIFY(source.contains(QStringLiteral("root.instanceData.serverAddress")));
        QVERIFY(source.contains(QStringLiteral("root.instanceData.serverPort")));
    }
    void editorDialogsInheritThemeFontScaleAndRadius() {
        QFile serverFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/ServerEditorDialog.qml"));
        QVERIFY(serverFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString serverSource = QString::fromUtf8(serverFile.readAll());
        QVERIFY(serverSource.contains(QStringLiteral("property string codeFontFamily")));
        QVERIFY(serverSource.contains(QStringLiteral("readonly property bool navyTheme")));
        QVERIFY(serverSource.contains(QStringLiteral("radius: root.cardRadius")));
        QFile importFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/ImportServersDialog.qml"));
        QVERIFY(importFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString importSource = QString::fromUtf8(importFile.readAll());
        QVERIFY(importSource.contains(QStringLiteral("property real uiScaleFactor")));
        QVERIFY(importSource.contains(QStringLiteral("font.family: root.codeFontFamily")));
    }

    void localHopDialogUsesThemeTokensAndScale() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/LocalHopDialog.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("readonly property bool navyTheme")));
        QVERIFY(source.contains(QStringLiteral("property real uiScaleFactor")));
        QVERIFY(source.contains(QStringLiteral("radius: root.cardRadius")));
    }

    void chainInstancesDisplayChainNameInsteadOfPlaceholderEndpoint() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/InstanceCard.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("root.instanceData.serverProtocol !== \"chain\"")));
        QVERIFY(source.contains(QStringLiteral("root.instanceData.server || \"—\"")));
    }

    void editorDialogsReceiveImportedCustomThemeTokens() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("customThemeTokens: window.customThemeTokens")));
        QFile dialogFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/ServerEditorDialog.qml"));
        QVERIFY(dialogFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString dialogSource = QString::fromUtf8(dialogFile.readAll());
        QVERIFY(dialogSource.contains(QStringLiteral("root.customThemeTokens.surface")));
        QVERIFY(dialogSource.contains(QStringLiteral("root.customThemeTokens.accentSoft")));
    }

    void serverEditorUsesAValidPresetAccentSoftFallback() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/ServerEditorDialog.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("function presetAccentSoft()")));
        QVERIFY(source.contains(QStringLiteral("root.customThemeTokens.accentSoft || root.presetAccentSoft()")));
        QVERIFY(!source.contains(QStringLiteral("accentSoft: root.customThemeTokens.accentSoft || {")));
    }

    void appearanceUsesPendingPreviewAndExplicitApply() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("property string pendingTheme: coreDeck.currentTheme")));
        QVERIFY(source.contains(QStringLiteral("property string pendingAccent: coreDeck.currentAccent")));
        QVERIFY(source.contains(QStringLiteral("enabled: pendingTheme !== coreDeck.currentTheme || pendingAccent !== coreDeck.currentAccent")));
        QVERIFY(source.contains(QStringLiteral("onClicked: pendingTheme = modelData.value")));
        QVERIFY(source.contains(QStringLiteral("onClicked: pendingAccent = modelData.name")));
        QVERIFY(source.contains(QStringLiteral("text: \"Follow system light/dark setting\"")));
        QVERIFY(source.contains(QStringLiteral("background: String(pendingPalette.background)")));
    }

    void appearanceApplyPreservesCustomSurfaceTokensWhenOnlyAccentChanges() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("if (pendingTheme !== coreDeck.currentTheme)")));
        QVERIFY(source.contains(QStringLiteral("if (pendingAccent !== coreDeck.currentAccent)")));
        QVERIFY(source.contains(QStringLiteral("function previewAccentRing()")));
        QVERIFY(source.contains(QStringLiteral("accentRing: String(previewAccentRing())")));
    }

    void pendingAppearancePreviewDoesNotRecolorOtherPages() {
        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        const int profileStart = source.indexOf(QStringLiteral("visible: pageName === \"Profile\""));
        const int appearanceStart = source.indexOf(QStringLiteral("visible: pageName === \"Appearance\""));
        QVERIFY(profileStart >= 0);
        QVERIFY(appearanceStart > profileStart);
        const QString profilePage = source.mid(profileStart, appearanceStart - profileStart);
        QVERIFY(profilePage.contains(QStringLiteral("height: 1; color: line")));
        QVERIFY(!profilePage.contains(QStringLiteral("pendingPalette")));
        QVERIFY(source.contains(QStringLiteral("Text { text: \"LIVE PREVIEW\"; color: pendingPalette.muted")));
    }


    void proxyChainHopSelectorsShowFullServerDetails() {
        QFile builderFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/ChainBuilderDialog.qml"));
        QVERIFY(builderFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString builder = QString::fromUtf8(builderFile.readAll());
        QVERIFY(builder.contains(QStringLiteral("modelData.name + \" · \" + modelData.address")));
        QVERIFY(builder.contains(QStringLiteral("modelData.transportDetails")));
        QVERIFY(builder.contains(QStringLiteral("modelData.tcpResult")));
        QVERIFY(builder.contains(QStringLiteral("modelData.realResult")));
        QVERIFY(builder.contains(QStringLiteral("modelData.speedResult")));
        QFile editorFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/ServerEditorDialog.qml"));
        QVERIFY(editorFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString editor = QString::fromUtf8(editorFile.readAll());
        QVERIFY(editor.contains(QStringLiteral("label: server.name + \" · \" + server.address")));
        QVERIFY(editor.contains(QStringLiteral("textRole: \"label\"")));
        QVERIFY(editor.contains(QStringLiteral("server.transportDetails")));
        QVERIFY(editor.contains(QStringLiteral("server.lastTestedLabel")));
    }


    void profileServerSortingIncludesLastTestedTimestamp() {
        QFile qmlFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(qmlFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString qml = QString::fromUtf8(qmlFile.readAll());
        QVERIFY(qml.contains(QStringLiteral("Last tested")));
        QVERIFY(qml.contains(QStringLiteral("a.lastTestedAt")));
        QVERIFY(qml.contains(QStringLiteral("return bv - av")));
        QFile backendFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/main_window.cpp"));
        QVERIFY(backendFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString backend = QString::fromUtf8(backendFile.readAll());
        QVERIFY(backend.contains(QStringLiteral("serverLastTestedAt_.value(server.id,storedTestTime)")));
    }

    void batchRealAndSpeedTestsRunOffTheUiThread() {
        QFile backendFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/main_window.cpp"));
        QVERIFY(backendFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString backend = QString::fromUtf8(backendFile.readAll());
        const int start = backend.indexOf(QStringLiteral("void MainWindow::testAllServerTunnels"));
        const int end = backend.indexOf(QStringLiteral("void MainWindow::testSelectedLatency"), start);
        QVERIFY(start >= 0);
        QVERIFY(end > start);
        const QString batch = backend.mid(start, end - start);
        QVERIFY(batch.contains(QStringLiteral("QThread::create")));
        QVERIFY(batch.contains(QStringLiteral("QNetworkAccessManager")));
        QVERIFY(!batch.contains(QStringLiteral("QProgressDialog")));
        QVERIFY(!batch.contains(QStringLiteral("QCoreApplication::processEvents")));
        QVERIFY(batch.contains(QStringLiteral("serverTestThread_")));
        QVERIFY(backend.contains(QStringLiteral("requestInterruption")));
    }

    void selectedServerModelIsCachedBetweenUnrelatedUiUpdates() {
        QFile backendFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/main_window.cpp"));
        QVERIFY(backendFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString backend = QString::fromUtf8(backendFile.readAll());
        QVERIFY(backend.contains(QStringLiteral("selectedProfileServersCacheValid_")));
        QVERIFY(backend.contains(QStringLiteral("selectedProfileServersCacheProfileId_")));
        QVERIFY(backend.contains(QStringLiteral("invalidateSelectedProfileServersCache")));
        QVERIFY(backend.contains(QStringLiteral("serverNames.reserve(profileServers.size())")));
    }

    void serverPickersShowFullConnectionAndPersistentTestDetails() {
        QFile mainFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(mainFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString mainQml = QString::fromUtf8(mainFile.readAll());
        QVERIFY(mainQml.contains(QStringLiteral("textRole: \"selectorLabel\"")));
        QVERIFY(mainQml.contains(QStringLiteral("serverField.model.findIndex")));
        QVERIFY(mainQml.contains(QStringLiteral("serverField.popup.close()")));
        QVERIFY(mainQml.contains(QStringLiteral("Remove duplicates")));
        QVERIFY(mainQml.contains(QStringLiteral("Remove tested invalid")));
        QVERIFY(mainQml.contains(QStringLiteral("modelData.lastTestedLabel")));
        QFile chainFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/ChainBuilderDialog.qml"));
        QVERIFY(chainFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString chainQml = QString::fromUtf8(chainFile.readAll());
        QVERIFY(chainQml.contains(QStringLiteral("modelData.tcpResult")));
        QVERIFY(chainQml.contains(QStringLiteral("modelData.realResult")));
        QVERIFY(chainQml.contains(QStringLiteral("modelData.speedResult")));
        QFile editorFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/ServerEditorDialog.qml"));
        QVERIFY(editorFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString editorQml = QString::fromUtf8(editorFile.readAll());
        QVERIFY(editorQml.contains(QStringLiteral("server.tcpResult")));
        QVERIFY(editorQml.contains(QStringLiteral("server.lastTestedLabel")));
        QFile backendFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/main_window.cpp"));
        QVERIFY(backendFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString backend = QString::fromUtf8(backendFile.readAll());
        QVERIFY(backend.contains(QStringLiteral("serverNames.reserve(profileServers.size())")));
        QVERIFY(backend.contains(QStringLiteral("item.insert(QStringLiteral(\"transportDetails\")")));
        QVERIFY(backend.contains(QStringLiteral("removeDuplicateServersFromUi")));
        QVERIFY(backend.contains(QStringLiteral("removeTestedInvalidServersFromUi")));
        QVERIFY(backend.contains(QStringLiteral("saveServerTestResult")));
        QVERIFY(backend.contains(QStringLiteral("scheduleServerUiRefresh")));
        QVERIFY(backend.contains(QStringLiteral("serverNames.reserve(profileServers.size())")));
    }

    void chainEditPreservesExistingMetadataAndStreamsSpeedPayloads() {
        QFile backendFile(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/main_window.cpp"));
        QVERIFY(backendFile.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString backend = QString::fromUtf8(backendFile.readAll());
        QVERIFY(backend.contains(QStringLiteral("chainSettings = existingSettings.object()")));
        QVERIFY(backend.contains(QStringLiteral("chainSettings.insert(QStringLiteral(\"serverIds\"), serverIds)")));
        QVERIFY(backend.contains(QStringLiteral("reply->readAll().size()")));
        QVERIFY(!backend.contains(QStringLiteral("const QByteArray responseBody=reply->readAll()")));
        const int batchStart = backend.indexOf(QStringLiteral("void MainWindow::testAllServerTunnels"));
        const int batchEnd = backend.indexOf(QStringLiteral("void MainWindow::testSelectedLatency"), batchStart);
        QVERIFY(batchStart >= 0);
        QVERIFY(batchEnd > batchStart);
        const QString batch = backend.mid(batchStart, batchEnd - batchStart);
        QVERIFY(!batch.contains(QStringLiteral("QProcess check;")));
        QVERIFY(batch.contains(QStringLiteral("qint64 receivedBytes=0")));
        QVERIFY(batch.contains(QStringLiteral("maxCoreLogTailBytes=16*1024")));
        QVERIFY(batch.contains(QStringLiteral("coreLogTail.remove(0,coreLogTail.size()-maxCoreLogTailBytes)")));
        QVERIFY(backend.contains(QStringLiteral("maxConcurrentTcpTests=32")));
        QVERIFY(backend.contains(QStringLiteral("probe->start(server.address,server.port,2000)")));
    }

};

QTEST_MAIN(QmlComponentTests)
#include "test_qml_components.moc"
