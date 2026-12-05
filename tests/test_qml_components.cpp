#include <QGuiApplication>
#include <QFile>
#include <QVector>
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
        QVERIFY(source.contains(QStringLiteral("name:\"Graphite\",value:\"graphite\",bg:page,surface:card")));
        QVERIFY(source.contains(QStringLiteral("bg:\"#0F1A2B\",surface:\"#18263F\"")));
        QVERIFY(source.contains(QStringLiteral("modelData.value === \"paper-light\" && coreDeck.currentTheme === \"light\"")));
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

#include <QGuiApplication>
#include <QFile>
#include <QVector>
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
        QVERIFY(source.contains(QStringLiteral("name:\"Graphite\",value:\"graphite\",bg:page,surface:card")));
        QVERIFY(source.contains(QStringLiteral("bg:\"#0F1A2B\",surface:\"#18263F\"")));
        QVERIFY(source.contains(QStringLiteral("modelData.value === \"paper-light\" && coreDeck.currentTheme === \"light\"")));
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

    void coreDeckMenuCanBeCreated() {
        QQmlEngine engine;
        QQmlComponent component(&engine, qmlFile(QStringLiteral("CoreDeckMenu.qml")));
        QVERIFY2(component.status() == QQmlComponent::Ready, qPrintable(component.errorString()));
        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        QCOMPARE(object->property("implicitWidth").toInt(), 236);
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

        QFile file(QStringLiteral(COREDECK_SOURCE_DIR) + QStringLiteral("/src/ui/qml/Main.qml"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        QVERIFY(source.contains(QStringLiteral("function themeTokensJson()")));
        QVERIFY(source.contains(QStringLiteral("themeExportFileDialog")));
        QVERIFY(source.contains(QStringLiteral("themeImportFileDialog")));
        QVERIFY(source.contains(QStringLiteral("coreDeck.importThemeFromFile(selectedFile.toString())")));
        QVERIFY(source.contains(QStringLiteral("coreDeck.saveTextFileFromUi(window.themeTokensJson(), selectedFile.toString())")));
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

    void coreDeckMenuCanBeCreated() {
        QQmlEngine engine;
        QQmlComponent component(&engine, qmlFile(QStringLiteral("CoreDeckMenu.qml")));
        QVERIFY2(component.status() == QQmlComponent::Ready, qPrintable(component.errorString()));
        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        QCOMPARE(object->property("implicitWidth").toInt(), 236);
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
