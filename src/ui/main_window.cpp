#include "ui/main_window.h"
#include "ui/context_menu_actions.h"
#include "ui/dashboard_layout.h"
#include "core/share_link_parser.h"
#include "core/subscription_payload_decoder.h"
#include "core/xray_adapter.h"
#include "core/xray_config_builder.h"
#include "core/singbox_adapter.h"
#include "core/singbox_config_builder.h"
#include "core/core_release_manager.h"
#include "runtime/latency_probe.h"
#include "runtime/rotating_log.h"
#include "infrastructure/storage_paths.h"
#include "application/port_allocator.h"
#include "core/core_validation_command.h"
#include "core/chain_server_resolver.h"
#include "core/singbox_traffic_parser.h"
#include "application/instance_actions.h"
#include <QSharedPointer>
#include <QAction>
#include <QActionGroup>
#include <QAbstractItemModel>
#include <algorithm>
#include <functional>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QMenu>
#include <QMenuBar>
#include <QTabBar>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QNetworkProxy>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QProgressDialog>
#include <QTcpSocket>
#include <QHostAddress>
#include <QTemporaryDir>
#include <QThread>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QFileDialog>
#include <QSaveFile>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QPlainTextEdit>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonParseError>
#include <QPushButton>
#include <QProcess>
#include <QListWidget>
#include <QLabel>
#include <QSet>
#include <QTextStream>
#include <QRegularExpression>

#include <QSpinBox>
#include <QSlider>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QSize>
#include <QSizePolicy>
#include <QSettings>
#include <QClipboard>
#include <QKeySequence>
#include <QApplication>
#include <QTimer>
#include <QTabWidget>
#include <QTableWidget>
#include <QToolBar>
#include <QUrl>
#include <QVBoxLayout>
#include <QWindow>
#include <QQmlContext>
#include <QQmlEngine>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QPainter>
#include <QPalette>
#include <QPair>
#include <QColor>
#include <QPainterPath>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QVector>
#include <QTextCursor>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QFont>

namespace coredeck {
namespace {
class ResponsiveDashboardHost final : public QWidget {
public:
    using QWidget::QWidget;
    std::function<void(int)> widthChanged;
protected:
    void resizeEvent(QResizeEvent* event) override {
        QWidget::resizeEvent(event);
        if (widthChanged) widthChanged(event->size().width());
    }
};

QPalette coreDeckPalette(const QString& theme) {
    if(theme.compare(QStringLiteral("system"),Qt::CaseInsensitive)==0){
        const QPalette systemPalette=QApplication::style()->standardPalette();
        const bool systemLight=systemPalette.color(QPalette::Window).lightness()>=128;
        QSettings settings;
        QString preset=settings.value(systemLight?QStringLiteral("ui/lightPreset"):QStringLiteral("ui/darkPreset"),
            systemLight?QStringLiteral("paper-light"):QStringLiteral("graphite")).toString();
        if(preset==QStringLiteral("system")||preset.isEmpty())preset=systemLight?QStringLiteral("paper-light"):QStringLiteral("graphite");
        return coreDeckPalette(preset);
    }

    const bool light=theme.compare(QStringLiteral("light"),Qt::CaseInsensitive)==0 ||
        theme.compare(QStringLiteral("paper-light"),Qt::CaseInsensitive)==0 ||
        theme.compare(QStringLiteral("sand-light"),Qt::CaseInsensitive)==0;
    QPalette palette=QApplication::palette();
    const auto set=[&palette](QPalette::ColorRole role,const char* value){
        palette.setColor(role,QColor(QString::fromLatin1(value)));
    };

    const QString preset=theme.toLower();
    if(preset==QStringLiteral("midnight-navy")){
        set(QPalette::Window,"#0F1A2B");set(QPalette::Dark,"#13203A");
        set(QPalette::Button,"#18263F");set(QPalette::AlternateBase,"#18263F");
        set(QPalette::Base,"#0F1A2B");set(QPalette::Mid,"#2A3A57");
        set(QPalette::Light,"#2A3A57");set(QPalette::WindowText,"#E8EEF8");
        set(QPalette::Text,"#E8EEF8");set(QPalette::ButtonText,"#E8EEF8");
        set(QPalette::ToolTipBase,"#18263F");set(QPalette::ToolTipText,"#E8EEF8");
    }else if(preset==QStringLiteral("oled-black")){
        set(QPalette::Window,"#000000");set(QPalette::Dark,"#050505");
        set(QPalette::Button,"#0D0D0F");set(QPalette::AlternateBase,"#0D0D0F");
        set(QPalette::Base,"#000000");set(QPalette::Mid,"#1F1F24");
        set(QPalette::Light,"#1F1F24");set(QPalette::WindowText,"#F2F2F2");
        set(QPalette::Text,"#F2F2F2");set(QPalette::ButtonText,"#F2F2F2");
        set(QPalette::ToolTipBase,"#0D0D0F");set(QPalette::ToolTipText,"#F2F2F2");
    }else if(preset==QStringLiteral("sand-light")){
        set(QPalette::Window,"#F5F1EA");set(QPalette::Dark,"#FBF8F3");
        set(QPalette::Button,"#FFFDF9");set(QPalette::AlternateBase,"#FFFDF9");
        set(QPalette::Base,"#F5F1EA");set(QPalette::Mid,"#E2DACB");
        set(QPalette::Light,"#E2DACB");set(QPalette::WindowText,"#2A2520");
        set(QPalette::Text,"#2A2520");set(QPalette::ButtonText,"#2A2520");
        set(QPalette::ToolTipBase,"#FFFDF9");set(QPalette::ToolTipText,"#2A2520");
    }else if(light){
        set(QPalette::Window,"#F4F6F9");set(QPalette::Dark,"#FFFFFF");
        set(QPalette::Button,"#FFFFFF");set(QPalette::AlternateBase,"#F0F2F5");
        set(QPalette::Base,"#F7F8FA");set(QPalette::Mid,"#CDD3DB");
        set(QPalette::Light,"#E1E5EB");set(QPalette::WindowText,"#12161D");
        set(QPalette::Text,"#12161D");set(QPalette::ButtonText,"#12161D");
        set(QPalette::ToolTipBase,"#FFFFFF");set(QPalette::ToolTipText,"#12161D");
    }else{
        set(QPalette::Window,"#0B0E13");set(QPalette::Dark,"#0E1218");
        set(QPalette::Button,"#12161D");set(QPalette::AlternateBase,"#171C24");
        set(QPalette::Base,"#0B0E13");set(QPalette::Mid,"#2A313C");
        set(QPalette::Light,"#222934");set(QPalette::WindowText,"#E6EAF0");
        set(QPalette::Text,"#E6EAF0");set(QPalette::ButtonText,"#E6EAF0");
        set(QPalette::ToolTipBase,"#12161D");set(QPalette::ToolTipText,"#E6EAF0");
    }

    QSettings settings;
    const QString accent=settings.value(QStringLiteral("ui/accent"),QStringLiteral("blue")).toString().toLower();
    const char* accentDark="#5B8CFF";const char* accentLight="#2F6BEF";
    const char* accentTextDark="#8FB0FF";const char* accentTextLight="#2556CC";
    if(accent==QStringLiteral("teal")){accentDark="#22B8A6";accentLight="#0E8577";accentTextDark="#5BD6C7";accentTextLight="#0B6E65";}
    else if(accent==QStringLiteral("violet")){accentDark="#9B7BFF";accentLight="#6A4BD8";accentTextDark="#B5A2FF";accentTextLight="#5537B7";}
    else if(accent==QStringLiteral("amber")){accentDark="#F5A524";accentLight="#A15C00";accentTextDark="#F5B86A";accentTextLight="#8A4F00";}
    else if(accent==QStringLiteral("rose")){accentDark="#F06A8D";accentLight="#C23A61";accentTextDark="#FF9AB4";accentTextLight="#A82D50";}
    set(QPalette::Highlight,light?accentLight:accentDark);
    set(QPalette::Link,light?accentTextLight:accentTextDark);
    set(QPalette::LinkVisited,light?"#6A4BD8":"#B5A2FF");
    set(QPalette::HighlightedText,light?"#FFFFFF":"#0B0E13");
    return palette;
}
bool validateLocalInboundPorts(const QJsonDocument& document,const Instance& instance,QString* error){
    const auto inbounds=document.object().value(QStringLiteral("inbounds")).toArray();
    bool socksFound=false,httpFound=false;
    for(const auto& value:inbounds){if(!value.isObject())continue;const auto inbound=value.toObject();
        const int port=inbound.value(QStringLiteral("port")).toInt();const QString protocol=inbound.value(QStringLiteral("protocol")).toString();const QString listen=inbound.value(QStringLiteral("listen")).toString();
        if(port==instance.socksPort&&protocol==QStringLiteral("socks")&&listen==QStringLiteral("127.0.0.1"))socksFound=true;
        if(port==instance.httpPort&&protocol==QStringLiteral("http")&&listen==QStringLiteral("127.0.0.1"))httpFound=true;
    }
    if(!socksFound||!httpFound){if(error)*error=QStringLiteral("Custom JSON must keep this Instance's loopback SOCKS and HTTP inbounds on ports %1 and %2.").arg(instance.socksPort).arg(instance.httpPort);return false;}
    return true;
}

QPair<bool,bool> profileContextCapabilities(const ProfileRepository* repository,const QUuid& profileId){
    if(!repository||profileId.isNull())return {false,false};
    const auto servers=repository->servers(profileId);
    const auto subscriptions=repository->subscriptions(profileId);
    const bool hasEnabledSubscription=std::any_of(subscriptions.cbegin(),subscriptions.cend(),[](const Subscription& subscription){return subscription.enabled;});
    return {!servers.isEmpty(),hasEnabledSubscription};
}
bool copyDirectoryTree(const QString& sourcePath,const QString& destinationPath){
    const QDir source(sourcePath);
    if(!QDir().mkpath(destinationPath))return false;
    if(!source.exists())return true;
    const auto entries=source.entryInfoList(QDir::NoDotAndDotDot|QDir::AllEntries|QDir::Hidden|QDir::System,QDir::DirsFirst|QDir::Name);
    for(const auto& entry:entries){
        const QString destination=QDir(destinationPath).filePath(entry.fileName());
        if(entry.isDir()){
            if(!copyDirectoryTree(entry.absoluteFilePath(),destination))return false;
        }else if(entry.isFile()){
            if(QFileInfo::exists(destination)||!QFile::copy(entry.absoluteFilePath(),destination))return false;
        }
    }
    return true;
}
bool replaceDirectoryTree(const QString& sourcePath,const QString& destinationPath){
    QDir destination(destinationPath);
    if(destination.exists()&&!destination.removeRecursively())return false;
    return copyDirectoryTree(sourcePath,destinationPath);
}
void applyTableFilter(QTableWidget* table,const QString& query){
    if(!table)return;
    const QString needle=query.trimmed();
    for(int row=0;row<table->rowCount();++row){
        bool visible=needle.isEmpty();
        for(int column=0;!visible&&column<table->columnCount();++column){
            const auto* item=table->item(row,column);
            if(item&&item->text().contains(needle,Qt::CaseInsensitive))visible=true;
        }
        table->setRowHidden(row,!visible);
    }
}
QJsonValue redactConfigSecrets(const QJsonValue& value){
    if(value.isObject()){
        QJsonObject result;
        const QJsonObject object=value.toObject();
        for(auto it=object.begin();it!=object.end();++it){
            const QString key=it.key().toLower();
            const bool secret=key.contains(QStringLiteral("password"))||key.contains(QStringLiteral("uuid"))||
                key.contains(QStringLiteral("privatekey"))||key.contains(QStringLiteral("publickey"))||
                key.contains(QStringLiteral("shortid"))||key.contains(QStringLiteral("secret"))||
                key.contains(QStringLiteral("token"));
            result.insert(it.key(),secret?QJsonValue(QStringLiteral("********")):redactConfigSecrets(it.value()));
        }
        return result;
    }
    if(value.isArray()){
        QJsonArray result;
        for(const auto& item:value.toArray())result.append(redactConfigSecrets(item));
        return result;
    }
    return value;
}
void appendCoreDeckEvent(const QString& message){
    const QString directory=StoragePaths::dataDirectory();
    QDir().mkpath(directory);
    const QString path=directory+QStringLiteral("/coredeck.log");
    const QFileInfo info(path);
    if(info.exists()&&info.size()>5*1024*1024){
        QFile::remove(path+QStringLiteral(".1"));
        QFile::rename(path,path+QStringLiteral(".1"));
    }
    QFile file(path);
    if(file.open(QIODevice::WriteOnly|QIODevice::Append|QIODevice::Text)){
        QTextStream stream(&file);
        stream<<QDateTime::currentDateTime().toString(Qt::ISODateWithMs)<<QStringLiteral(" [INFO] ")<<message<<Qt::endl;
    }
}
QString formatTrafficBytes(quint64 bytes){
    static const QStringList units{QStringLiteral("B"),QStringLiteral("KB"),QStringLiteral("MB"),QStringLiteral("GB"),QStringLiteral("TB")};
    double value=static_cast<double>(bytes);int unit=0;while(value>=1024.0&&unit<units.size()-1){value/=1024.0;++unit;}
    return QStringLiteral("%1 %2").arg(value,0,'f',unit==0?0:2).arg(units.at(unit));
}
class JsonSyntaxHighlighter final : public QSyntaxHighlighter {
public:
    explicit JsonSyntaxHighlighter(QTextDocument* document):QSyntaxHighlighter(document){updateTheme();}
    void updateTheme(){
        const bool light=QApplication::palette().color(QPalette::Window).lightness()>=128;
        keyFormat_.setForeground(QColor(light?"#2556CC":"#8FB0FF"));keyFormat_.setFontWeight(QFont::DemiBold);
        stringFormat_.setForeground(QColor(light?"#1F7A3A":"#9DD49A"));
        numberFormat_.setForeground(QColor(light?"#A15C00":"#F5B86A"));
        literalFormat_.setForeground(QColor(light?"#8A3FB8":"#D99BF0"));
        punctuationFormat_.setForeground(QColor(light?"#5E6875":"#8B95A3"));
    }
protected:
    void highlightBlock(const QString& text) override {
        static const QRegularExpression token(QStringLiteral(R"JSON("(?:\\.|[^"\\])*"(?=\\s*:))JSON"));
        static const QRegularExpression strings(QStringLiteral(R"JSON("(?:\\.|[^"\\])*")JSON"));
        static const QRegularExpression numbers(QStringLiteral("-?\\b(?:0|[1-9][0-9]*)(?:\\.[0-9]+)?(?:[eE][+-]?[0-9]+)?\\b"));
        static const QRegularExpression literals(QStringLiteral("\\b(?:true|false|null)\\b"));
        auto apply=[&](const QRegularExpression& expression,const QTextCharFormat& format){auto it=expression.globalMatch(text);while(it.hasNext()){const auto match=it.next();setFormat(match.capturedStart(),match.capturedLength(),format);}};
        apply(strings,stringFormat_);apply(token,keyFormat_);apply(numbers,numberFormat_);apply(literals,literalFormat_);
        for(int i=0;i<text.size();++i)if(QStringLiteral("{}[]:,").contains(text.at(i)))setFormat(i,1,punctuationFormat_);
    }
private:
    QTextCharFormat keyFormat_,stringFormat_,numberFormat_,literalFormat_,punctuationFormat_;
};
void refreshJsonHighlighters(QWidget* root){
    if(!root)return;
    for(QObject* child:root->findChildren<QObject*>())
        if(auto* highlighter=dynamic_cast<JsonSyntaxHighlighter*>(child)){highlighter->updateTheme();highlighter->rehighlight();}
}
class BandwidthChart final:public QWidget{
public:
    explicit BandwidthChart(QWidget* parent=nullptr):QWidget(parent){setMinimumHeight(210);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);for(int i=0;i<48;++i){download_.append(0);upload_.append(0);}}
    void setTraffic(quint64 upload,quint64 download){upload_.append(static_cast<qreal>(upload));download_.append(static_cast<qreal>(download));while(upload_.size()>48){upload_.removeFirst();download_.removeFirst();}update();}
protected:
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.fillRect(rect(),palette().color(QPalette::Button));
        const QRectF area=rect().adjusted(12,10,-12,-12);if(area.width()<10||area.height()<10)return;
        p.setPen(QPen(palette().color(QPalette::Mid),1,Qt::DashLine));for(int i=1;i<4;++i){const qreal y=area.top()+area.height()*i/4.0;p.drawLine(QPointF(area.left(),y),QPointF(area.right(),y));}
        qreal maxValue=1;for(qreal v:download_)maxValue=qMax(maxValue,v);for(qreal v:upload_)maxValue=qMax(maxValue,v);
        auto makePath=[&](const QVector<qreal>& values){QPainterPath path;for(int i=0;i<values.size();++i){const qreal x=area.left()+area.width()*i/qMax(1,static_cast<int>(values.size())-1);const qreal y=area.bottom()-(values.at(i)/maxValue)*(area.height()*0.88);if(i==0)path.moveTo(x,y);else path.lineTo(x,y);}return path;};
        const QPainterPath downPath=makePath(download_),upPath=makePath(upload_);QPainterPath fill=downPath;fill.lineTo(area.bottomRight());fill.lineTo(area.bottomLeft());fill.closeSubpath();
        p.fillPath(fill,QColor(91,140,255,36));p.setPen(QPen(palette().color(QPalette::Link),2));p.drawPath(downPath);p.setPen(QPen(QColor("#F5A524"),2));p.drawPath(upPath);
    }
private:QVector<qreal> download_,upload_;
};
}
MainWindow::~MainWindow(){
    if(serverTestThread_&&serverTestThread_->isRunning()){
        serverTestThread_->requestInterruption();
        serverTestThread_->wait(20000);
    }
}
MainWindow::MainWindow(QWidget* parent):QMainWindow(parent){
    {
        const QString fontSetting = QSettings().value(QStringLiteral("ui/font"), QStringLiteral("system")).toString();
        QFont appFont = QApplication::font();
        appFont.setFamily(fontSetting == QStringLiteral("system")
            ? QFontDatabase::systemFont(QFontDatabase::GeneralFont).family()
            : fontSetting);
        QApplication::setFont(appFont);
    }
    setWindowTitle(QStringLiteral("CoreDeck — Multi-Instance Proxy Manager"));setWindowFlag(Qt::FramelessWindowHint, true);resize(1440,900);setMinimumSize(1100,700);
    QSettings themeSettings;
    const QString startupTheme=themeSettings.value(QStringLiteral("ui/theme"),QStringLiteral("dark")).toString();
    QApplication::setPalette(coreDeckPalette(startupTheme));
    const QString baseStyleSheet=QString::fromUtf8(R"STYLE(
        QMainWindow,QDialog{background:palette(window);color:palette(window-text);}
        QWidget{font-family:"Inter","Noto Sans","Segoe UI",sans-serif;font-size:9pt;color:palette(window-text);}
        QMenuBar{background:palette(window);color:palette(window-text);border-bottom:1px solid palette(mid);padding:2px 8px;}
        QMenuBar::item{padding:7px 11px;background:transparent;border-radius:4px;}
        QMenuBar::item:selected{background:palette(alternate-base);color:palette(window-text);}
        QMenu{background:palette(base);color:palette(text);border:1px solid palette(mid);padding:5px;}
        QMenu::item{padding:7px 28px 7px 12px;border-radius:4px;}
        QMenu::item:selected{background:palette(highlight);color:palette(highlighted-text);}
        QMenu::separator{height:1px;background:palette(mid);margin:5px 8px;}
        QToolBar#primaryToolBar{background:palette(window);border:0;border-bottom:1px solid palette(mid);spacing:5px;padding:5px 10px;}
        QToolButton{background:transparent;color:palette(button-text);border:1px solid transparent;border-radius:5px;padding:6px 9px;}
        QToolButton:hover{background:palette(alternate-base);border-color:palette(mid);}
        QTabWidget::pane{border:1px solid palette(mid);background:palette(window);top:-1px;}
        QTabBar::tab{background:palette(alternate-base);color:palette(text);padding:8px 14px;border:1px solid palette(mid);margin-right:2px;}
        QTabBar::tab:selected{background:palette(button);color:palette(window-text);border-bottom:2px solid palette(highlight);}
        QTableWidget{background:palette(base);alternate-background-color:palette(alternate-base);color:palette(text);gridline-color:transparent;border:1px solid palette(mid);selection-background-color:palette(highlight);selection-color:palette(highlighted-text);outline:0;}
        QTableWidget::item{padding:7px 8px;border:0;border-bottom:1px solid palette(mid);}
        QTableWidget::item:selected{background:palette(highlight);color:palette(highlighted-text);}
        QHeaderView::section{background:palette(button);color:palette(text);padding:9px 8px;border:0;border-bottom:1px solid palette(mid);font-size:8pt;font-weight:650;}
        QStatusBar{background:palette(window);color:palette(text);border-top:1px solid palette(mid);padding:3px 8px;min-height:20px;}
        QLineEdit,QSpinBox,QComboBox,QPlainTextEdit,QListWidget{background:palette(base);color:palette(text);border:1px solid palette(mid);border-radius:5px;padding:7px;selection-background-color:palette(highlight);}
        QLineEdit:focus,QSpinBox:focus,QComboBox:focus,QPlainTextEdit:focus{border:1px solid palette(highlight);}
        QComboBox::drop-down{border:0;width:24px;}
        QCheckBox{spacing:8px;color:palette(text);}
        QPushButton{background:palette(alternate-base);color:palette(button-text);border:1px solid palette(mid);border-radius:7px;padding:8px 14px;min-height:40px;font-weight:600;}
QPushButton#sidebarStartAllButton{background:rgba(63,207,142,0.12);border-color:#3FCF8E;color:#3FCF8E;}
QPushButton#sidebarStopAllButton{background:rgba(242,109,109,0.12);border-color:#F26D6D;color:#F26D6D;}
        QPushButton:hover{background:palette(alternate-base);border-color:palette(highlight);}
        QPushButton:pressed{background:palette(mid);}
        QPushButton:disabled{background:palette(alternate-base);color:palette(mid);border-color:palette(mid);}
        QPushButton#primaryButton{background:palette(highlight);border-color:palette(highlight);color:palette(highlighted-text);}
        QPushButton#successButton{background:palette(button);border-color:#3b9862;color:palette(button-text);}
        QPushButton#dangerButton{background:palette(button);border-color:#c45c68;color:palette(button-text);}
        QDialogButtonBox QPushButton{min-width:88px;}
        QScrollArea{background:transparent;border:0;}
        QScrollBar:vertical{background:palette(alternate-base);width:9px;margin:2px;border-radius:4px;}
        QScrollBar::handle:vertical{background:palette(mid);min-height:26px;border-radius:4px;}
        QScrollBar::handle:vertical:hover{background:palette(highlight);}
        QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}
        QFrame#summaryCard{background:palette(button);border:1px solid palette(mid);border-radius:12px;}
        QFrame#appHeader{background:palette(dark);border:0;border-bottom:1px solid palette(mid);border-radius:0;}
QFrame#instanceEditorPanel,QFrame#instanceListPanel{background:palette(button);border:1px solid palette(mid);border-radius:12px;}
    QFrame#instanceDetailCell{background:palette(alternate-base);border:1px solid palette(mid);border-radius:8px;}
QTabWidget::pane{border:0;background:palette(window);top:0;}
        QFrame#coredeckSidebar{background:palette(dark);border:0;border-right:1px solid palette(mid);border-radius:0;}
        QFrame#activeInstanceCard{background:palette(button);border:1px solid palette(mid);border-radius:7px;}
        QPushButton[navButton="true"]{background:transparent;border:1px solid transparent;text-align:left;padding:8px 10px;color:palette(text);border-radius:7px;min-height:38px;}
QPushButton[navButton="true"][compact="true"]{text-align:center;padding:8px 0;}
        QPushButton[navButton="true"]:hover{background:palette(button);color:palette(window-text);}
        QPushButton[navButton="true"][active="true"]{background:palette(alternate-base);border:1px solid palette(highlight);color:palette(highlight);}
    )STYLE");
    const auto applyUiAppearance=[this,baseStyleSheet](const QString& density,int fontScale,const QString& uiFont,const QString& codeFont,int radius){
        QString style=baseStyleSheet;fontScale=qBound(80,fontScale,140);radius=qBound(0,radius,20);
        style.replace(QStringLiteral("\"Inter\""),QStringLiteral("\"%1\"").arg(uiFont));
        style.replace(QStringLiteral("font-size:9pt"),QStringLiteral("font-size:%1pt").arg(9.0*fontScale/100.0,0,'f',1));
        style.replace(QStringLiteral("font-size:8pt"),QStringLiteral("font-size:%1pt").arg(8.0*fontScale/100.0,0,'f',1));
        style.replace(QStringLiteral("border-radius:12px"),QStringLiteral("border-radius:%1px").arg(radius));
        if(density==QStringLiteral("compact")){
            style.replace(QStringLiteral("padding:7px 12px"),QStringLiteral("padding:4px 8px"));
            style.replace(QStringLiteral("padding:7px 8px"),QStringLiteral("padding:4px 6px"));
            style.replace(QStringLiteral("padding:7px;"),QStringLiteral("padding:4px;"));
            style.replace(QStringLiteral("padding:8px 14px"),QStringLiteral("padding:5px 10px"));
            style.replace(QStringLiteral("padding:6px 9px"),QStringLiteral("padding:4px 6px"));
            style.replace(QStringLiteral("padding:9px 8px"),QStringLiteral("padding:6px 6px"));
            style.replace(QStringLiteral("padding:7px 9px"),QStringLiteral("padding:5px 7px"));
        }else if(density==QStringLiteral("spacious")){
            style.replace(QStringLiteral("padding:7px 12px"),QStringLiteral("padding:12px 18px"));
            style.replace(QStringLiteral("padding:7px 8px"),QStringLiteral("padding:10px 12px"));
            style.replace(QStringLiteral("padding:7px;"),QStringLiteral("padding:10px;"));
            style.replace(QStringLiteral("padding:8px 14px"),QStringLiteral("padding:12px 18px"));
        }
        setStyleSheet(style);
        const QFont editorFont(codeFont,10);
        for(auto* editor:findChildren<QPlainTextEdit*>())editor->setFont(editorFont);
    };
    QSettings initialAppearanceSettings;
    applyUiAppearance(initialAppearanceSettings.value(QStringLiteral("ui/density"),QStringLiteral("comfortable")).toString(),
        initialAppearanceSettings.value(QStringLiteral("ui/fontScale"),100).toInt(),
        initialAppearanceSettings.value(QStringLiteral("ui/fontFamily"),QStringLiteral("Inter")).toString(),
        initialAppearanceSettings.value(QStringLiteral("ui/codeFont"),QStringLiteral("JetBrains Mono")).toString(),
        initialAppearanceSettings.value(QStringLiteral("ui/cornerRadius"),12).toInt());

    const QString dataDirectory=StoragePaths::dataDirectory();
    if(!QDir().mkpath(dataDirectory)) {
        QMessageBox::critical(this,QStringLiteral("Storage error"),QStringLiteral("Could not create the application data directory."));
    } else {
        const QString path=dataDirectory+QStringLiteral("/coredeck.sqlite");
        databasePath_=path;
        databaseConnection_=std::make_unique<DatabaseConnection>(path);
        if(!databaseConnection_->isOpen()) {
            QMessageBox::critical(this,QStringLiteral("Database error"),databaseConnection_->lastError());
        } else {
            repository_=std::make_unique<InstanceRepository>(databaseConnection_->database());
            profileRepository_=std::make_unique<ProfileRepository>(databaseConnection_->database());
            if(!repository_->isOpen()||!profileRepository_->isOpen()) {
                const QString error=repository_->isOpen()?profileRepository_->lastError():repository_->lastError();
                QMessageBox::critical(this,QStringLiteral("Database error"),error);
            } else if(!repository_->resetTransientStates()) {
                QMessageBox::critical(this,QStringLiteral("Database error"),repository_->lastError());
            } else {
                const auto saved=repository_->all();
                for(const auto& x:saved) {
                    QString error;
                    if(!registry_.add(x,&error))
                        QMessageBox::warning(this,QStringLiteral("Invalid saved Instance"),x.name+QStringLiteral(": ")+error);
                }
                if(saved.isEmpty()) {
                    Instance x;x.name=QStringLiteral("Default");QString error;
                    if(!registry_.add(x,&error)||!repository_->save(x)) {
                        registry_.remove(x.id);
                        QMessageBox::warning(this,QStringLiteral("Default Instance"),error.isEmpty()?repository_->lastError():error);
                    }
                }
            }
        }
    }
    networkManager_=new QNetworkAccessManager(this);
    trafficNetworkManager_=new QNetworkAccessManager(this);trafficNetworkManager_->setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
    auto* toolbar=addToolBar(QStringLiteral("CoreDeck"));
    toolbar->setObjectName(QStringLiteral("primaryToolBar"));
    toolbar->setMovable(false);
    toolbar->hide();
    toolbar->setFloatable(false);
    toolbar->setIconSize(QSize(18,18));
    const auto action=[this](const QString& s){return new QAction(s,this);};
    auto* addInstanceAction=action(QStringLiteral("Add Instance"));auto* editInstanceAction=action(QStringLiteral("Edit Instance"));auto* removeInstanceAction=action(QStringLiteral("Remove Instance"));auto* autoStartAction=action(QStringLiteral("Toggle Auto-start"));
    auto* startAction=action(QStringLiteral("Start Instance"));auto* stopAction=action(QStringLiteral("Stop Instance"));auto* restartAction=action(QStringLiteral("Restart Instance"));auto* startAllAction=action(QStringLiteral("Start All"));auto* stopAllAction=action(QStringLiteral("Stop All"));
    auto* addProfileAction=action(QStringLiteral("New Profile"));auto* editProfileAction=action(QStringLiteral("Edit Profile"));auto* deleteProfileAction=action(QStringLiteral("Delete Profile"));auto* addServerAction=action(QStringLiteral("Add Server"));auto* editServerAction=action(QStringLiteral("Edit Server"));auto* importAction=action(QStringLiteral("Import Links"));auto* removeServerAction=action(QStringLiteral("Remove Server"));
    auto* addSubscriptionAction=action(QStringLiteral("Add Subscription"));auto* editSubscriptionAction=action(QStringLiteral("Edit Subscription"));auto* removeSubscriptionAction=action(QStringLiteral("Remove Subscription"));auto* refreshSubscriptionsAction=action(QStringLiteral("Refresh Subscriptions"));auto* viewLogsAction=action(QStringLiteral("View Logs"));auto* buildChainAction=action(QStringLiteral("Proxy Chain…"));auto* editJsonAction=action(QStringLiteral("Edit JSON"));auto* latencyAction=action(QStringLiteral("Test TCP Latency"));auto* tunnelTestAction=action(QStringLiteral("Test Tunnel / Speed"));
    connect(addInstanceAction,&QAction::triggered,this,[this]{addInstance();});auto* duplicateInstanceAction=new QAction(style()->standardIcon(QStyle::SP_FileDialogNewFolder),QStringLiteral("Duplicate Instance"),this);connect(duplicateInstanceAction,&QAction::triggered,this,[this]{duplicateSelectedInstance();});connect(editInstanceAction,&QAction::triggered,this,[this]{editSelectedInstance();});connect(removeInstanceAction,&QAction::triggered,this,[this]{removeSelectedInstance();});connect(autoStartAction,&QAction::triggered,this,[this]{toggleAutoStart();});
    connect(startAction,&QAction::triggered,this,[this]{startSelectedInstance();});connect(stopAction,&QAction::triggered,this,[this]{stopSelectedInstance();});connect(restartAction,&QAction::triggered,this,[this]{restartSelectedInstance();});connect(startAllAction,&QAction::triggered,this,[this]{startAllInstances();});connect(stopAllAction,&QAction::triggered,this,[this]{stopAllInstances();});
    connect(addProfileAction,&QAction::triggered,this,[this]{addProfile();});connect(editProfileAction,&QAction::triggered,this,[this]{
        if(workspaceTabs_&&workspaceTabs_->currentIndex()==2&&profilesOverviewTable_&&profilesOverviewTable_->currentRow()>=0){
            const QString id=profilesOverviewTable_->item(profilesOverviewTable_->currentRow(),0)->data(Qt::UserRole).toString();
            for(int i=10;i<workspaceTabs_->count();++i)if(workspaceTabs_->widget(i)->property("profileId").toString()==id){workspaceTabs_->setCurrentIndex(i);break;}
        }
        editSelectedProfile();
    });
    connect(deleteProfileAction,&QAction::triggered,this,[this]{
        if(workspaceTabs_&&workspaceTabs_->currentIndex()==2&&profilesOverviewTable_&&profilesOverviewTable_->currentRow()>=0){
            const QString id=profilesOverviewTable_->item(profilesOverviewTable_->currentRow(),0)->data(Qt::UserRole).toString();
            for(int i=10;i<workspaceTabs_->count();++i)if(workspaceTabs_->widget(i)->property("profileId").toString()==id){workspaceTabs_->setCurrentIndex(i);break;}
        }
        deleteSelectedProfile();
    });connect(addServerAction,&QAction::triggered,this,[this]{addServer();});connect(editServerAction,&QAction::triggered,this,[this]{editSelectedServer();});connect(importAction,&QAction::triggered,this,[this]{importServerLinks();});connect(removeServerAction,&QAction::triggered,this,[this]{removeSelectedServer();});
    connect(addSubscriptionAction,&QAction::triggered,this,[this]{addSubscription();});connect(editSubscriptionAction,&QAction::triggered,this,[this]{editSelectedSubscription();});connect(removeSubscriptionAction,&QAction::triggered,this,[this]{removeSelectedSubscription();});connect(refreshSubscriptionsAction,&QAction::triggered,this,[this]{refreshSubscriptions();});connect(viewLogsAction,&QAction::triggered,this,[this]{viewSelectedInstanceLogs();});connect(buildChainAction,&QAction::triggered,this,[this]{buildChain();});connect(editJsonAction,&QAction::triggered,this,[this]{editRawConfig();});connect(latencyAction,&QAction::triggered,this,[this]{testSelectedLatency();});connect(tunnelTestAction,&QAction::triggered,this,[this]{testSelectedTunnel();});
    const auto setIcon=[this](QAction* a,QStyle::StandardPixmap p){if(a)a->setIcon(style()->standardIcon(p));};
    setIcon(addInstanceAction,QStyle::SP_FileDialogNewFolder);setIcon(editInstanceAction,QStyle::SP_FileDialogDetailedView);setIcon(removeInstanceAction,QStyle::SP_TrashIcon);setIcon(autoStartAction,QStyle::SP_DialogApplyButton);setIcon(startAction,QStyle::SP_MediaPlay);setIcon(stopAction,QStyle::SP_MediaStop);setIcon(restartAction,QStyle::SP_BrowserReload);setIcon(startAllAction,QStyle::SP_MediaPlay);setIcon(stopAllAction,QStyle::SP_MediaStop);setIcon(addProfileAction,QStyle::SP_DirOpenIcon);setIcon(editProfileAction,QStyle::SP_FileDialogDetailedView);setIcon(deleteProfileAction,QStyle::SP_TrashIcon);setIcon(addServerAction,QStyle::SP_ComputerIcon);setIcon(editServerAction,QStyle::SP_FileDialogDetailedView);setIcon(removeServerAction,QStyle::SP_TrashIcon);setIcon(importAction,QStyle::SP_DialogOpenButton);setIcon(addSubscriptionAction,QStyle::SP_DirLinkIcon);setIcon(editSubscriptionAction,QStyle::SP_FileDialogDetailedView);setIcon(removeSubscriptionAction,QStyle::SP_TrashIcon);setIcon(refreshSubscriptionsAction,QStyle::SP_BrowserReload);setIcon(latencyAction,QStyle::SP_ArrowRight);setIcon(tunnelTestAction,QStyle::SP_ComputerIcon);setIcon(viewLogsAction,QStyle::SP_FileDialogInfoView);setIcon(buildChainAction,QStyle::SP_FileDialogListView);setIcon(editJsonAction,QStyle::SP_FileDialogDetailedView);
    // Keep only frequent actions visible; advanced operations remain in the menus.
    toolbar->addAction(addInstanceAction);
    toolbar->addSeparator();
    toolbar->addAction(startAction);
    toolbar->addAction(stopAction);
    toolbar->addSeparator();
    toolbar->addAction(addProfileAction);
    toolbar->addAction(addServerAction);
    toolbar->addAction(importAction);
    toolbar->addSeparator();
    toolbar->addAction(addSubscriptionAction);
    toolbar->addAction(refreshSubscriptionsAction);
    toolbar->addSeparator();
    toolbar->addAction(tunnelTestAction);
    addInstanceAction->setToolTip(QStringLiteral("Create a new independent Instance"));
    startAction->setToolTip(QStringLiteral("Start the selected Instance"));
    stopAction->setToolTip(QStringLiteral("Stop the selected Instance"));
    addProfileAction->setToolTip(QStringLiteral("Create a Profile workspace"));
    addServerAction->setToolTip(QStringLiteral("Add a server to the active Profile"));
    importAction->setToolTip(QStringLiteral("Import server share links"));
    addSubscriptionAction->setToolTip(QStringLiteral("Add a subscription to the active Profile"));
    refreshSubscriptionsAction->setToolTip(QStringLiteral("Refresh subscriptions"));
    tunnelTestAction->setToolTip(QStringLiteral("Measure traffic through the selected Instance SOCKS5 proxy"));
    auto* addMenu=menuBar()->addMenu(QStringLiteral("Add"));
    addMenu->addAction(addInstanceAction);
    addMenu->addAction(addProfileAction);
    addMenu->addSeparator();
    auto* addServerMenu=addMenu->addMenu(QStringLiteral("Server"));
    const QStringList supportedProtocols{QStringLiteral("vless"),QStringLiteral("vmess"),QStringLiteral("trojan"),QStringLiteral("shadowsocks"),QStringLiteral("socks"),QStringLiteral("http"),QStringLiteral("hysteria2"),QStringLiteral("tuic"),QStringLiteral("anytls"),QStringLiteral("naive"),QStringLiteral("wireguard")};
    const QList<QPair<QString,QString>> serverTypes{
        {QStringLiteral("VLESS"),QStringLiteral("vless")},
        {QStringLiteral("VMess"),QStringLiteral("vmess")},
        {QStringLiteral("Trojan"),QStringLiteral("trojan")},
        {QStringLiteral("Shadowsocks"),QStringLiteral("shadowsocks")},
        {QStringLiteral("SOCKS"),QStringLiteral("socks")},
        {QStringLiteral("HTTP"),QStringLiteral("http")},
        {QStringLiteral("Hysteria2"),QStringLiteral("hysteria2")},
        {QStringLiteral("WireGuard"),QStringLiteral("wireguard")},
        {QStringLiteral("TUIC"),QStringLiteral("tuic")},
        {QStringLiteral("AnyTLS"),QStringLiteral("anytls")},
        {QStringLiteral("NaiveProxy"),QStringLiteral("naive")}
    };
    for(const auto& type:serverTypes){
        auto* item=addServerMenu->addAction(type.first);
        const bool supported=supportedProtocols.contains(type.second);
        item->setEnabled(supported);
        if(supported)connect(item,&QAction::triggered,this,[this,protocol=type.second]{addServer(protocol);});
        else item->setToolTip(QStringLiteral("Protocol adapter is not implemented."));
    }
    addServerMenu->addAction(importAction);
    auto* importChainArchiveAction=addServerMenu->addAction(QStringLiteral("Import Proxy Chain Archive…"));
    connect(importChainArchiveAction,&QAction::triggered,this,[this]{importProxyChain();});
    addServerMenu->addSeparator();
    addServerMenu->addAction(buildChainAction);
    addMenu->addAction(addSubscriptionAction);
    auto* fileMenu=menuBar()->addMenu(QStringLiteral("File"));
    fileMenu->addAction(addInstanceAction);fileMenu->addAction(duplicateInstanceAction);fileMenu->addAction(editInstanceAction);fileMenu->addAction(removeInstanceAction);fileMenu->addAction(autoStartAction);fileMenu->addSeparator();fileMenu->addAction(startAction);fileMenu->addAction(stopAction);fileMenu->addAction(restartAction);fileMenu->addSeparator();fileMenu->addAction(startAllAction);fileMenu->addAction(stopAllAction);fileMenu->addSeparator();
    auto* backupMenuAction=fileMenu->addAction(QStringLiteral("Backup Data…"));connect(backupMenuAction,&QAction::triggered,this,[this]{backupData();});
    auto* restoreMenuAction=fileMenu->addAction(QStringLiteral("Restore Backup…"));connect(restoreMenuAction,&QAction::triggered,this,[this]{restoreData();});
    fileMenu->addSeparator();auto* exitAction=fileMenu->addAction(QStringLiteral("Exit"));connect(exitAction,&QAction::triggered,this,&QWidget::close);
    auto* profileMenu=menuBar()->addMenu(QStringLiteral("Profiles"));
    profileMenu->addAction(addProfileAction);profileMenu->addAction(editProfileAction);profileMenu->addAction(deleteProfileAction);
    profileMenu->addSeparator();auto* duplicateProfileAction=profileMenu->addAction(QStringLiteral("Duplicate Active Profile"));connect(duplicateProfileAction,&QAction::triggered,this,[this]{duplicateSelectedProfile();});
    auto* copyServerAction=new QAction(QStringLiteral("Copy Server"),this);copyServerAction->setShortcut(QKeySequence::Copy);connect(copyServerAction,&QAction::triggered,this,[this]{copySelectedServer();});
    auto* pasteServerAction=new QAction(QStringLiteral("Paste Server"),this);pasteServerAction->setShortcut(QKeySequence::Paste);connect(pasteServerAction,&QAction::triggered,this,[this]{pasteServers();});
    auto* subscriptionMenu=menuBar()->addMenu(QStringLiteral("Subscriptions"));
    subscriptionMenu->addAction(addSubscriptionAction);subscriptionMenu->addAction(editSubscriptionAction);subscriptionMenu->addAction(removeSubscriptionAction);subscriptionMenu->addSeparator();subscriptionMenu->addAction(refreshSubscriptionsAction);
    auto* viewMenu=menuBar()->addMenu(QStringLiteral("View"));
    auto* showToolbarAction=viewMenu->addAction(QStringLiteral("Show Toolbar"));showToolbarAction->setCheckable(true);
    QSettings uiSettings;int savedToolbarStyle=uiSettings.value(QStringLiteral("ui/toolbarStyle"),static_cast<int>(Qt::ToolButtonTextBesideIcon)).toInt();
    if(savedToolbarStyle!=Qt::ToolButtonTextBesideIcon&&savedToolbarStyle!=Qt::ToolButtonIconOnly&&savedToolbarStyle!=Qt::ToolButtonTextOnly)
        savedToolbarStyle=static_cast<int>(Qt::ToolButtonTextBesideIcon);
    const bool savedToolbarVisible=uiSettings.value(QStringLiteral("ui/toolbarVisible"),false).toBool();
    toolbar->setToolButtonStyle(static_cast<Qt::ToolButtonStyle>(savedToolbarStyle));toolbar->setVisible(savedToolbarVisible);showToolbarAction->setChecked(savedToolbarVisible);
    connect(showToolbarAction,&QAction::toggled,this,[toolbar](bool visible){toolbar->setVisible(visible);QSettings settings;settings.setValue(QStringLiteral("ui/toolbarVisible"),visible);});
    toolbar->hide();showToolbarAction->setChecked(false);showToolbarAction->setEnabled(false);
    auto* toolbarStyleMenu=viewMenu->addMenu(QStringLiteral("Toolbar Appearance"));
    toolbarStyleMenu->setEnabled(false);
    auto* styleGroup=new QActionGroup(this);styleGroup->setExclusive(true);
    const QList<QPair<QString,Qt::ToolButtonStyle>> toolbarStyles{
        {QStringLiteral("Icon and Text"),Qt::ToolButtonTextBesideIcon},
        {QStringLiteral("Icons Only"),Qt::ToolButtonIconOnly},
        {QStringLiteral("Text Only"),Qt::ToolButtonTextOnly}
    };
    for(const auto& item:toolbarStyles){auto* choice=toolbarStyleMenu->addAction(item.first);choice->setCheckable(true);styleGroup->addAction(choice);choice->setChecked(savedToolbarStyle==static_cast<int>(item.second));connect(choice,&QAction::triggered,this,[toolbar,style=item.second]{toolbar->setToolButtonStyle(style);QSettings settings;settings.setValue(QStringLiteral("ui/toolbarStyle"),static_cast<int>(style));});}
    auto* hideToolbarAction=toolbarStyleMenu->addAction(QStringLiteral("Hide Toolbar"));connect(hideToolbarAction,&QAction::triggered,this,[toolbar,showToolbarAction]{toolbar->hide();showToolbarAction->setChecked(false);QSettings settings;settings.setValue(QStringLiteral("ui/toolbarVisible"),false);});
    auto* toolsMenu=menuBar()->addMenu(QStringLiteral("Tools"));auto* coreManagerAction=toolsMenu->addAction(QStringLiteral("Core Manager…"));connect(coreManagerAction,&QAction::triggered,this,[this]{workspaceTabs_->setCurrentIndex(4);});toolsMenu->addSeparator();toolsMenu->addAction(editJsonAction);toolsMenu->addAction(viewLogsAction);toolsMenu->addAction(latencyAction);toolsMenu->addAction(tunnelTestAction);auto* batchTunnelAction=toolsMenu->addAction(QStringLiteral("Test all tunnels in Active Profile"));connect(batchTunnelAction,&QAction::triggered,this,[this]{testAllServerTunnels(activeProfileId());});toolsMenu->addSeparator();auto* dnsRoutingAction=toolsMenu->addAction(style()->standardIcon(QStyle::SP_DriveNetIcon),QStringLiteral("DNS && Routing…"));connect(dnsRoutingAction,&QAction::triggered,this,[this]{editDnsRouting();});auto* backupAction=toolsMenu->addAction(style()->standardIcon(QStyle::SP_DialogSaveButton),QStringLiteral("Backup Data…"));connect(backupAction,&QAction::triggered,this,[this]{backupData();});auto* restoreAction=toolsMenu->addAction(style()->standardIcon(QStyle::SP_DialogOpenButton),QStringLiteral("Restore Backup…"));connect(restoreAction,&QAction::triggered,this,[this]{restoreData();});
    auto* helpMenu=menuBar()->addMenu(QStringLiteral("Help"));auto* aboutAction=helpMenu->addAction(QStringLiteral("About CoreDeck"));connect(aboutAction,&QAction::triggered,this,[this]{QMessageBox::about(this,QStringLiteral("About CoreDeck"),QStringLiteral("CoreDeck — independent multi-Instance proxy client\nC++20 · Qt 6 · Xray runtime"));});
    // Consolidate the command menus into the navigation model used by the new shell.
    menuBar()->removeAction(subscriptionMenu->menuAction());
    auto* editMenu=menuBar()->addMenu(QStringLiteral("Edit"));
    editMenu->addAction(copyServerAction);editMenu->addAction(pasteServerAction);
    editMenu->addSeparator();editMenu->addAction(editInstanceAction);editMenu->addAction(editServerAction);editMenu->addAction(removeServerAction);
    auto* instancesMenu=menuBar()->addMenu(QStringLiteral("Instances"));
    instancesMenu->addAction(addInstanceAction);instancesMenu->addAction(duplicateInstanceAction);
    instancesMenu->addAction(editInstanceAction);instancesMenu->addAction(removeInstanceAction);
    instancesMenu->addSeparator();instancesMenu->addAction(startAction);instancesMenu->addAction(stopAction);instancesMenu->addAction(restartAction);
    instancesMenu->addSeparator();instancesMenu->addAction(startAllAction);instancesMenu->addAction(stopAllAction);instancesMenu->addAction(autoStartAction);
    profileMenu->addSeparator();profileMenu->addAction(addSubscriptionAction);profileMenu->addAction(editSubscriptionAction);
    profileMenu->addAction(removeSubscriptionAction);profileMenu->addAction(refreshSubscriptionsAction);
    auto* settingsMenu=menuBar()->addMenu(QStringLiteral("Settings"));
    auto* appearanceSubmenu=settingsMenu->addMenu(QStringLiteral("Appearance"));
    const QString startupPreset=startupTheme==QStringLiteral("dark")?QStringLiteral("graphite"):startupTheme==QStringLiteral("light")?QStringLiteral("paper-light"):startupTheme;
    for(const auto& option:QList<QPair<QString,QString>>{
        {QStringLiteral("Follow System"),QStringLiteral("system")},
        {QStringLiteral("Graphite"),QStringLiteral("graphite")},
        {QStringLiteral("Paper Light"),QStringLiteral("paper-light")}
    }){
        auto* themeAction=appearanceSubmenu->addAction(option.first);themeAction->setCheckable(true);themeAction->setData(option.second);
        themeAction->setChecked(startupPreset==option.second);
        connect(themeAction,&QAction::triggered,this,[this,option]{
            if(auto* choice=findChild<QComboBox*>(QStringLiteral("themeChoice")))choice->setCurrentIndex(choice->findData(option.second));
            else{QSettings settings;settings.setValue(QStringLiteral("ui/theme"),option.second);QApplication::setPalette(coreDeckPalette(option.second));refreshJsonHighlighters(this);}
        });
    }
    auto* coreSettingsSubmenu=settingsMenu->addMenu(QStringLiteral("Cores"));
    auto* openCoreSettings=coreSettingsSubmenu->addAction(QStringLiteral("Manage Xray / sing-box…"));
    connect(openCoreSettings,&QAction::triggered,this,[this]{workspaceTabs_->setCurrentIndex(4);});
    auto* networkSettingsSubmenu=settingsMenu->addMenu(QStringLiteral("Network"));
    networkSettingsSubmenu->addAction(dnsRoutingAction);
    auto* storageSettingsSubmenu=settingsMenu->addMenu(QStringLiteral("Storage"));
    storageSettingsSubmenu->addAction(backupAction);storageSettingsSubmenu->addAction(restoreAction);
    auto* advancedSettingsSubmenu=settingsMenu->addMenu(QStringLiteral("Advanced"));
    advancedSettingsSubmenu->addAction(editJsonAction);
    auto* generalSettingsAction=settingsMenu->addAction(QStringLiteral("General Settings…"));
    connect(generalSettingsAction,&QAction::triggered,this,[this]{workspaceTabs_->setCurrentIndex(7);});
    // Keep the visible menu order predictable and consistent across platforms.
    const QList<QMenu*> orderedMenus{fileMenu,editMenu,viewMenu,profileMenu,instancesMenu,subscriptionMenu,toolsMenu,settingsMenu,helpMenu,addMenu};
    for(auto* menu:orderedMenus)menuBar()->removeAction(menu->menuAction());
    for(auto* menu:orderedMenus)menuBar()->addMenu(menu);
    menuBar()->hide();

    workspaceTabs_=new QTabWidget(this);workspaceTabs_->setDocumentMode(true);workspaceTabs_->tabBar()->hide();if(auto* profileTabBar=workspaceTabs_->findChild<QTabBar*>()){profileTabBar->setContextMenuPolicy(Qt::CustomContextMenu);connect(profileTabBar,&QWidget::customContextMenuRequested,this,[this,profileTabBar](const QPoint& point){const int index=profileTabBar->tabAt(point);if(index<10)return;workspaceTabs_->setCurrentIndex(index);QMenu menu(this);const auto capabilities=profileContextCapabilities(profileRepository_.get(),activeProfileId());const auto actions=ui::addProfileContextActions(menu,capabilities.first,capabilities.second);const auto* selected=menu.exec(profileTabBar->mapToGlobal(point));if(selected==actions.open)return;else if(selected==actions.rename)editSelectedProfile();else if(selected==actions.remove)deleteSelectedProfile();else if(selected==actions.testServers)testAllServerLatencies(activeProfileId());else if(selected==actions.testTunnels)testAllServerTunnels(activeProfileId());else if(selected==actions.duplicate)duplicateSelectedProfile();else if(selected==actions.addServer)addServer();else if(selected==actions.refreshSubscriptions)refreshSubscriptions();});}instanceTable_=new QTableWidget(this);instanceTable_->setColumnCount(10);instanceTable_->setHorizontalHeaderLabels({QStringLiteral("Instance"),QStringLiteral("Core"),QStringLiteral("Profile"),QStringLiteral("Selected server / Chain"),QStringLiteral("SOCKS"),QStringLiteral("HTTP"),QStringLiteral("Status"),QStringLiteral("Auto-start"),QStringLiteral("Upload"),QStringLiteral("Download")});instanceTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);instanceTable_->verticalHeader()->hide();instanceTable_->verticalHeader()->setDefaultSectionSize(44);instanceTable_->setShowGrid(false);instanceTable_->setAlternatingRowColors(true);instanceTable_->setSelectionBehavior(QAbstractItemView::SelectRows);instanceTable_->setSelectionMode(QAbstractItemView::SingleSelection);instanceTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);instanceTable_->setContextMenuPolicy(Qt::CustomContextMenu);connect(instanceTable_,&QWidget::customContextMenuRequested,this,[this](const QPoint& point){const int row=instanceTable_->rowAt(point.y());if(row<0)return;instanceTable_->selectRow(row);QMenu menu(this);const Instance* contextInstance=registry_.find(QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString()));if(!contextInstance)return;const auto actions=ui::addInstanceContextActions(menu,*contextInstance);auto* start=actions.start;auto* stop=actions.stop;auto* restart=actions.restart;auto* edit=actions.edit;auto* duplicate=actions.duplicate;auto* logs=actions.logs;auto* dns=actions.dnsRouting;auto* autoStart=actions.autoStart;auto* remove=actions.remove;const auto* chosen=menu.exec(instanceTable_->viewport()->mapToGlobal(point));if(chosen==start)startSelectedInstance();else if(chosen==stop)stopSelectedInstance();else if(chosen==restart)restartSelectedInstance();else if(chosen==edit)editSelectedInstance();else if(chosen==duplicate)duplicateSelectedInstance();else if(chosen==logs)viewSelectedInstanceLogs();else if(chosen==dns)editDnsRouting();else if(chosen==autoStart)toggleAutoStart();else if(chosen==remove)removeSelectedInstance();});auto* dashboardPage=new QWidget(workspaceTabs_);
    auto* dashboardLayout=new QVBoxLayout(dashboardPage);
    dashboardLayout->setContentsMargins(28,32,28,32);
    dashboardLayout->setSpacing(16);
    auto* dashboardHeading=new QHBoxLayout;
    auto* dashboardTitle=new QLabel(QStringLiteral("Dashboard"),dashboardPage);
    dashboardTitle->setStyleSheet(QStringLiteral("font-size:26px;font-weight:700;color:palette(window-text);"));
    auto* dashboardSubtitle=new QLabel(QStringLiteral("Overview of your independent proxy instances"),dashboardPage);
    dashboardSubtitle->setStyleSheet(QStringLiteral("color:palette(text);font-size:11px;"));
    auto* headingText=new QVBoxLayout;headingText->setSpacing(3);headingText->addWidget(dashboardTitle);headingText->addWidget(dashboardSubtitle);
    dashboardHeading->addLayout(headingText);dashboardHeading->addStretch();
    auto* dashboardStartAll=new QPushButton(QStringLiteral("Start All"),dashboardPage);dashboardStartAll->setObjectName(QStringLiteral("successButton"));
    auto* dashboardStopAll=new QPushButton(QStringLiteral("Stop All"),dashboardPage);dashboardStopAll->setObjectName(QStringLiteral("dangerButton"));
    connect(dashboardStartAll,&QPushButton::clicked,this,[this]{startAllInstances();});
    connect(dashboardStopAll,&QPushButton::clicked,this,[this]{stopAllInstances();});
    auto* addInstanceButton=new QPushButton(QStringLiteral("+ New Instance"),dashboardPage);
    connect(addInstanceButton,&QPushButton::clicked,this,[this]{addInstance();});
    dashboardHeading->addWidget(dashboardStartAll);dashboardHeading->addWidget(dashboardStopAll);dashboardHeading->addWidget(addInstanceButton);
    dashboardLayout->addLayout(dashboardHeading);
    auto* summaryRow=new QHBoxLayout;summaryRow->setSpacing(12);
    auto makeSummaryCard=[&](const QString& heading,QLabel** valueLabel){
        auto* card=new QFrame(dashboardPage);card->setObjectName(QStringLiteral("summaryCard"));
        auto* layout=new QVBoxLayout(card);layout->setContentsMargins(16,13,16,13);layout->setSpacing(5);
        auto* title=new QLabel(heading,card);title->setStyleSheet(QStringLiteral("color:palette(text);font-size:10px;font-weight:700;"));
        *valueLabel=new QLabel(QStringLiteral("0"),card);(*valueLabel)->setStyleSheet(QStringLiteral("color:palette(window-text);font-size:30px;font-weight:700;"));
        layout->addWidget(title);layout->addWidget(*valueLabel);summaryRow->addWidget(card,1);
    };
    makeSummaryCard(QStringLiteral("INSTANCES"),&instancesSummaryLabel_);
    makeSummaryCard(QStringLiteral("RUNNING"),&runningSummaryLabel_);
    makeSummaryCard(QStringLiteral("SAVED SERVERS"),&profilesSummaryLabel_);
    makeSummaryCard(QStringLiteral("TRAFFIC TODAY"),&serversSummaryLabel_);
    dashboardLayout->addLayout(summaryRow);

    auto* instanceCardsHeading=new QHBoxLayout;
    auto* instanceCardsTitle=new QLabel(QStringLiteral("YOUR INSTANCES"),dashboardPage);
    instanceCardsTitle->setStyleSheet(QStringLiteral("font-size:11px;font-weight:700;color:palette(text);"));
    auto* instanceCardsHint=new QLabel(QStringLiteral("Manage each independent proxy runtime"),dashboardPage);
    instanceCardsHint->setStyleSheet(QStringLiteral("font-size:10px;color:palette(text);"));
    instanceCardsHeading->addWidget(instanceCardsTitle);instanceCardsHeading->addStretch();instanceCardsHeading->addWidget(instanceCardsHint);
    dashboardLayout->addLayout(instanceCardsHeading);
    dashboardInstancesScroll_=new QScrollArea(dashboardPage);dashboardInstancesScroll_->setObjectName(QStringLiteral("dashboardInstancesScroll"));
    dashboardInstancesScroll_->setWidgetResizable(true);dashboardInstancesScroll_->setFrameShape(QFrame::NoFrame);
    dashboardInstancesScroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    dashboardInstancesScroll_->setMinimumHeight(190);
    dashboardInstancesScroll_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    auto* instanceCardsHost=new ResponsiveDashboardHost(dashboardInstancesScroll_);
    instanceCardsHost->setObjectName(QStringLiteral("dashboardInstancesHost"));
    dashboardInstancesGrid_=new QGridLayout(instanceCardsHost);
    dashboardInstancesGrid_->setContentsMargins(1,1,6,1);
    dashboardInstancesGrid_->setHorizontalSpacing(12);
    dashboardInstancesGrid_->setVerticalSpacing(12);
    auto* cardGrid=dashboardInstancesGrid_;
    instanceCardsHost->widthChanged=[cardGrid](int width){
        const int columns=dashboard::columnsForWidth(width);
        const int cardWidth=dashboard::cardWidthForViewport(width,columns);
        const int previousColumns=cardGrid->columnCount();
        for(int column=0;column<previousColumns;++column)cardGrid->setColumnStretch(column,0);
        QList<QWidget*> cards;
        while(QLayoutItem* item=cardGrid->takeAt(0)){
            if(QWidget* widget=item->widget())cards.append(widget);
            delete item;
        }
        for(qsizetype i=0;i<cards.size();++i){
            QWidget* card=cards.at(i);
            if(card->objectName()==QStringLiteral("dashboardInstancesEmpty")){
                cardGrid->addWidget(card,0,0,1,columns);
            }else{
                card->setFixedWidth(cardWidth);
                cardGrid->addWidget(card,dashboard::rowForIndex(static_cast<int>(i),columns),dashboard::columnForIndex(static_cast<int>(i),columns),1,1,Qt::AlignHCenter);
            }
        }
        for(int column=0;column<columns;++column)cardGrid->setColumnStretch(column,1);
    };
    dashboardInstancesScroll_->setWidget(instanceCardsHost);
    dashboardLayout->addWidget(dashboardInstancesScroll_,1);
    auto* telemetryRow=new QHBoxLayout;telemetryRow->setSpacing(12);
    auto makeInfoCard=[&](const QString& heading,const QString& objectName,QLabel** value){
        auto* card=new QFrame(dashboardPage);card->setObjectName(QStringLiteral("summaryCard"));
        auto* layout=new QVBoxLayout(card);layout->setContentsMargins(15,12,15,12);layout->setSpacing(7);
        auto* title=new QLabel(heading,card);title->setStyleSheet(QStringLiteral("color:palette(text);font-size:10px;font-weight:700;"));
        *value=new QLabel(QStringLiteral("—"),card);(*value)->setObjectName(objectName);
        (*value)->setWordWrap(true);(*value)->setStyleSheet(QStringLiteral("color:palette(window-text);font-size:12px;font-weight:600;"));
        layout->addWidget(title);layout->addWidget(*value);telemetryRow->addWidget(card,1);
    };
    QLabel* outboundValue=nullptr;QLabel* processValue=nullptr;QLabel* trafficValue=nullptr;
    makeInfoCard(QStringLiteral("ACTIVE OUTBOUND NODE"),QStringLiteral("activeOutboundValue"),&outboundValue);
    makeInfoCard(QStringLiteral("PROCESS STATE"),QStringLiteral("activeProcessValue"),&processValue);
    makeInfoCard(QStringLiteral("TRAFFIC TOTALS  ·  UP / DOWN"),QStringLiteral("activeTrafficValue"),&trafficValue);
    dashboardLayout->addLayout(telemetryRow);
    auto* dashboardChartHeading=new QHBoxLayout;
    auto* dashboardChartTitle=new QLabel(QStringLiteral("REAL-TIME BANDWIDTH TELEMETRY (KB/S)"),dashboardPage);
    dashboardChartTitle->setStyleSheet(QStringLiteral("font-size:10px;font-weight:700;color:palette(text);"));
    auto* downloadLegend=new QLabel(QStringLiteral("● Download"),dashboardPage);downloadLegend->setStyleSheet(QStringLiteral("color:#8FB0FF;font-size:10px;"));
    auto* uploadLegend=new QLabel(QStringLiteral("● Upload"),dashboardPage);uploadLegend->setStyleSheet(QStringLiteral("color:#F5A524;font-size:10px;"));
    dashboardChartHeading->addWidget(dashboardChartTitle);dashboardChartHeading->addStretch();dashboardChartHeading->addWidget(downloadLegend);dashboardChartHeading->addWidget(uploadLegend);
    dashboardLayout->addLayout(dashboardChartHeading);
    auto* dashboardChart=new BandwidthChart(dashboardPage);dashboardChart->setObjectName(QStringLiteral("dashboardTrafficChart"));
    dashboardChart->setStyleSheet(QStringLiteral("border:1px solid palette(mid);border-radius:8px;"));dashboardLayout->addWidget(dashboardChart);
    auto* coreCard=new QFrame(dashboardPage);coreCard->setObjectName(QStringLiteral("summaryCard"));
    auto* coreLayout=new QVBoxLayout(coreCard);coreLayout->setContentsMargins(15,12,15,12);coreLayout->setSpacing(8);
    auto* coreHeading=new QLabel(QStringLiteral("INSTALLED PROXY CORES"),coreCard);
    coreHeading->setStyleSheet(QStringLiteral("color:palette(window-text);font-size:11px;font-weight:700;"));coreLayout->addWidget(coreHeading);
    auto addCoreStatus=[&](const QString& name,const QString& executable){
        auto* row=new QHBoxLayout;auto* nameLabel=new QLabel(name,coreCard);
        auto* stateLabel=new QLabel(executable.isEmpty()?QStringLiteral("Not installed"):QStringLiteral("Ready"),coreCard);
        stateLabel->setStyleSheet(executable.isEmpty()?QStringLiteral("color:#d5a85a;font-size:10px;"):QStringLiteral("color:#65c887;font-size:10px;"));
        row->addWidget(nameLabel);row->addStretch();row->addWidget(stateLabel);coreLayout->addLayout(row);
    };
    addCoreStatus(QStringLiteral("Xray-core"),XrayAdapter().findExecutable(QCoreApplication::applicationDirPath()));
    addCoreStatus(QStringLiteral("sing-box"),SingBoxAdapter().findExecutable(QCoreApplication::applicationDirPath()));
    auto* coreManagerButton=new QPushButton(QStringLiteral("Open Core Manager"),coreCard);
    connect(coreManagerButton,&QPushButton::clicked,this,[this]{workspaceTabs_->setCurrentIndex(4);});coreLayout->addWidget(coreManagerButton);

    auto* dashboardBottomRow=new QHBoxLayout;dashboardBottomRow->setSpacing(12);
    auto* recentEventsCard=new QFrame(dashboardPage);recentEventsCard->setObjectName(QStringLiteral("summaryCard"));
    auto* recentEventsLayout=new QVBoxLayout(recentEventsCard);recentEventsLayout->setContentsMargins(15,12,15,12);recentEventsLayout->setSpacing(7);
    auto* recentEventsTitle=new QLabel(QStringLiteral("RECENT EVENTS"),recentEventsCard);
    recentEventsTitle->setStyleSheet(QStringLiteral("font-size:10px;font-weight:700;color:palette(text);"));
    dashboardRecentEvents_=new QPlainTextEdit(recentEventsCard);dashboardRecentEvents_->setReadOnly(true);
    dashboardRecentEvents_->setMaximumHeight(112);dashboardRecentEvents_->setMinimumHeight(92);
    dashboardRecentEvents_->setLineWrapMode(QPlainTextEdit::WidgetWidth);dashboardRecentEvents_->setPlaceholderText(QStringLiteral("Instance and Profile activity will appear here."));
    recentEventsLayout->addWidget(recentEventsTitle);recentEventsLayout->addWidget(dashboardRecentEvents_);
    dashboardBottomRow->addWidget(recentEventsCard,2);

    auto* systemProxyCard=new QFrame(dashboardPage);systemProxyCard->setObjectName(QStringLiteral("summaryCard"));
    auto* systemProxyLayout=new QVBoxLayout(systemProxyCard);systemProxyLayout->setContentsMargins(15,12,15,12);systemProxyLayout->setSpacing(8);
    auto* systemProxyTitle=new QLabel(QStringLiteral("SYSTEM PROXY"),systemProxyCard);
    systemProxyTitle->setStyleSheet(QStringLiteral("font-size:10px;font-weight:700;color:palette(text);"));
    auto* systemProxyStatus=new QLabel(QStringLiteral("Not configured"),systemProxyCard);
    systemProxyStatus->setObjectName(QStringLiteral("systemProxyStatus"));
    systemProxyStatus->setStyleSheet(QStringLiteral("font-size:15px;font-weight:700;color:#D5A85A;"));
    auto* systemProxyDescription=new QLabel(QStringLiteral("System-wide routing is not enabled. Instance-local SOCKS and HTTP ports remain available."),systemProxyCard);
    systemProxyDescription->setWordWrap(true);systemProxyDescription->setStyleSheet(QStringLiteral("font-size:10px;color:palette(text);"));
    auto* systemProxySettingsButton=new QPushButton(QStringLiteral("Open Network Settings"),systemProxyCard);
    connect(systemProxySettingsButton,&QPushButton::clicked,this,[this]{workspaceTabs_->setCurrentIndex(7);});
    systemProxyLayout->addWidget(systemProxyTitle);systemProxyLayout->addWidget(systemProxyStatus);
    systemProxyLayout->addWidget(systemProxyDescription,1);systemProxyLayout->addWidget(systemProxySettingsButton);
    dashboardBottomRow->addWidget(systemProxyCard,1);
    dashboardBottomRow->addWidget(coreCard,1);
    dashboardLayout->addLayout(dashboardBottomRow);

    workspaceTabs_->addTab(dashboardPage,QStringLiteral("Dashboard"));

    // Dedicated Instances workspace: the dashboard remains an overview, while
    // operational management gets the full-width table and its own controls.
    auto* instancesPage=new QWidget(workspaceTabs_);auto* instancesLayout=new QVBoxLayout(instancesPage);
    instancesLayout->setContentsMargins(28,32,28,32);instancesLayout->setSpacing(12);
    auto* instancesHeading=new QHBoxLayout;auto* instancesTitle=new QLabel(QStringLiteral("Instances"),instancesPage);
    instancesTitle->setStyleSheet(QStringLiteral("font-size:26px;font-weight:700;color:palette(window-text);"));
    instancesHeading->addWidget(instancesTitle);instancesHeading->addStretch();
    auto* instanceSearch=new QLineEdit(instancesPage);instanceSearch->setClearButtonEnabled(true);
    instanceSearch->setMaximumWidth(340);instanceSearch->setPlaceholderText(QStringLiteral("Search instances, profiles, servers or ports…"));
    instancesHeading->addWidget(instanceSearch);
    auto* newInstancePageButton=new QPushButton(QStringLiteral("+ New Instance"),instancesPage);
    connect(newInstancePageButton,&QPushButton::clicked,this,[this]{addInstance();});instancesHeading->addWidget(newInstancePageButton);
    instancesLayout->addLayout(instancesHeading);
    auto* instanceWorkspace=new QWidget(instancesPage);
    auto* instanceWorkspaceLayout=new QHBoxLayout(instanceWorkspace);
    instanceWorkspaceLayout->setObjectName(QStringLiteral("instanceWorkspaceLayout"));
    instanceWorkspaceLayout->setContentsMargins(0,0,0,0);instanceWorkspaceLayout->setSpacing(14);

    auto* instanceListPanel=new QFrame(instanceWorkspace);instanceListPanel->setObjectName(QStringLiteral("instanceListPanel"));
    instanceListPanel->setMinimumWidth(300);instanceListPanel->setMaximumWidth(440);
    auto* instanceListLayout=new QVBoxLayout(instanceListPanel);
    instanceListLayout->setContentsMargins(14,14,14,14);instanceListLayout->setSpacing(10);
    auto* instanceListTitle=new QLabel(QStringLiteral("INSTANCES"),instanceListPanel);
    instanceListTitle->setStyleSheet(QStringLiteral("font-size:11px;font-weight:700;color:palette(text);"));
    instanceListLayout->addWidget(instanceListTitle);
    instanceListWidget_=new QListWidget(instanceListPanel);
    instanceListWidget_->setObjectName(QStringLiteral("instanceListWidget"));
    instanceListWidget_->setFrameShape(QFrame::NoFrame);
    instanceListWidget_->setSpacing(6);
    instanceListWidget_->setSelectionMode(QAbstractItemView::SingleSelection);
    instanceListWidget_->setContextMenuPolicy(Qt::CustomContextMenu);
    instanceListLayout->addWidget(instanceListWidget_,1);
    auto* instanceTip=new QFrame(instanceListPanel);instanceTip->setObjectName(QStringLiteral("summaryCard"));
    auto* tipLayout=new QVBoxLayout(instanceTip);tipLayout->setContentsMargins(12,10,12,10);tipLayout->setSpacing(5);
    auto* tipTitle=new QLabel(QStringLiteral("USE IN YOUR BROWSER"),instanceTip);
    tipTitle->setStyleSheet(QStringLiteral("font-size:10px;font-weight:700;color:palette(text);"));
    auto* tipText=new QLabel(QStringLiteral("Point your browser at the selected Instance's local SOCKS port."),instanceTip);
    tipText->setWordWrap(true);tipText->setStyleSheet(QStringLiteral("font-size:11px;color:palette(text);"));
    auto* tipCommand=new QLabel(QStringLiteral("--proxy-server=socks5://127.0.0.1:10808"),instanceTip);
    tipCommand->setTextInteractionFlags(Qt::TextSelectableByMouse);
    tipCommand->setStyleSheet(QStringLiteral("font-family:'JetBrains Mono',monospace;font-size:10px;color:palette(link);"));
    tipLayout->addWidget(tipTitle);tipLayout->addWidget(tipText);tipLayout->addWidget(tipCommand);
    instanceListLayout->addWidget(instanceTip);

    auto* instanceEditorPanel=new QFrame(instanceWorkspace);instanceEditorPanel->setObjectName(QStringLiteral("instanceEditorPanel"));
    auto* instanceEditorLayout=new QVBoxLayout(instanceEditorPanel);
    instanceEditorLayout->setContentsMargins(18,16,18,16);instanceEditorLayout->setSpacing(14);
    auto* editorHeading=new QHBoxLayout;
    auto* editorHeadingText=new QVBoxLayout;editorHeadingText->setSpacing(3);
    auto* editorEyebrow=new QLabel(QStringLiteral("INSTANCE EDITOR"),instanceEditorPanel);
    editorEyebrow->setStyleSheet(QStringLiteral("font-size:10px;font-weight:700;color:palette(text);"));
    auto* editorName=new QLabel(QStringLiteral("Select an Instance"),instanceEditorPanel);
    editorName->setObjectName(QStringLiteral("instanceDetailName"));
    editorName->setStyleSheet(QStringLiteral("font-size:20px;font-weight:700;color:palette(window-text);"));
    editorHeadingText->addWidget(editorEyebrow);editorHeadingText->addWidget(editorName);
    auto* editorStatus=new QLabel(QStringLiteral("○ STOPPED"),instanceEditorPanel);
    editorStatus->setObjectName(QStringLiteral("instanceDetailStatus"));
    editorStatus->setStyleSheet(QStringLiteral("font-size:10px;font-weight:700;color:palette(text);"));
    editorHeading->addLayout(editorHeadingText);editorHeading->addStretch();editorHeading->addWidget(editorStatus);
    instanceEditorLayout->addLayout(editorHeading);
    auto* instanceDetailsGrid=new QGridLayout;instanceDetailsGrid->setHorizontalSpacing(12);instanceDetailsGrid->setVerticalSpacing(12);
    auto addInstanceDetail=[&](int row,int column,const QString& caption,const QString& objectName){
        auto* cell=new QFrame(instanceEditorPanel);cell->setObjectName(QStringLiteral("instanceDetailCell"));
        auto* cellLayout=new QVBoxLayout(cell);cellLayout->setContentsMargins(12,10,12,10);cellLayout->setSpacing(5);
        auto* label=new QLabel(caption,cell);label->setStyleSheet(QStringLiteral("font-size:10px;font-weight:700;color:palette(text);"));
        auto* value=new QLabel(QStringLiteral("—"),cell);value->setObjectName(objectName);value->setWordWrap(true);
        value->setStyleSheet(QStringLiteral("font-size:13px;font-weight:600;color:palette(window-text);"));
        cellLayout->addWidget(label);cellLayout->addWidget(value);instanceDetailsGrid->addWidget(cell,row,column);
    };
    addInstanceDetail(0,0,QStringLiteral("CORE"),QStringLiteral("instanceDetailCore"));
    addInstanceDetail(0,1,QStringLiteral("PROFILE"),QStringLiteral("instanceDetailProfile"));
    addInstanceDetail(1,0,QStringLiteral("OUTBOUND"),QStringLiteral("instanceDetailOutbound"));
    addInstanceDetail(1,1,QStringLiteral("CHAIN"),QStringLiteral("instanceDetailChain"));
    addInstanceDetail(2,0,QStringLiteral("INBOUND PORTS"),QStringLiteral("instanceDetailPorts"));
    addInstanceDetail(2,1,QStringLiteral("START WITH COREDECK"),QStringLiteral("instanceDetailAutoStart"));
    addInstanceDetail(3,0,QStringLiteral("SESSION TRAFFIC"),QStringLiteral("instanceDetailTraffic"));
    instanceEditorLayout->addLayout(instanceDetailsGrid);
    auto* instanceActions=new QGridLayout;instanceActions->setHorizontalSpacing(8);instanceActions->setVerticalSpacing(8);
    int actionIndex=0;
    auto addInstanceActionButton=[&](const QString& text,const QString& object,const std::function<void()>& callback){
        auto* button=new QPushButton(text,instanceEditorPanel);button->setObjectName(object);
        button->setMinimumHeight(36);connect(button,&QPushButton::clicked,this,callback);
        instanceActions->addWidget(button,actionIndex/3,actionIndex%3);++actionIndex;return button;
    };
    addInstanceActionButton(QStringLiteral("Start"),QStringLiteral("successButton"),[this]{startSelectedInstance();});
    addInstanceActionButton(QStringLiteral("Stop"),QStringLiteral("dangerButton"),[this]{stopSelectedInstance();});
    addInstanceActionButton(QStringLiteral("Restart"),QString(),[this]{restartSelectedInstance();});
    addInstanceActionButton(QStringLiteral("Edit settings"),QString(),[this]{editSelectedInstance();});
    addInstanceActionButton(QStringLiteral("Open JSON"),QString(),[this]{
        if(!instanceTable_||instanceTable_->currentRow()<0||!configEditorInstanceSelector_)return;
        const QString id=instanceTable_->item(instanceTable_->currentRow(),0)->data(Qt::UserRole).toString();
        workspaceTabs_->setCurrentIndex(8);configEditorInstanceSelector_->setCurrentIndex(configEditorInstanceSelector_->findData(id));refreshConfigEditor();
    });
    addInstanceActionButton(QStringLiteral("Duplicate"),QString(),[this]{duplicateSelectedInstance();});
    addInstanceActionButton(QStringLiteral("DNS & Routing"),QString(),[this]{editDnsRouting();});
    addInstanceActionButton(QStringLiteral("Auto-start"),QString(),[this]{toggleAutoStart();});
    addInstanceActionButton(QStringLiteral("Remove"),QStringLiteral("dangerButton"),[this]{removeSelectedInstance();});
    auto* startAllPageButton=new QPushButton(QStringLiteral("Start All"),instanceEditorPanel);
    auto* stopAllPageButton=new QPushButton(QStringLiteral("Stop All"),instanceEditorPanel);
    startAllPageButton->setObjectName(QStringLiteral("successButton"));stopAllPageButton->setObjectName(QStringLiteral("dangerButton"));
    instanceActions->addWidget(startAllPageButton,3,0);instanceActions->addWidget(stopAllPageButton,3,1);
    connect(startAllPageButton,&QPushButton::clicked,this,[this]{startAllInstances();});
    connect(stopAllPageButton,&QPushButton::clicked,this,[this]{stopAllInstances();});
    instanceEditorLayout->addLayout(instanceActions);instanceEditorLayout->addStretch();

    instanceWorkspaceLayout->addWidget(instanceListPanel,4);
    instanceWorkspaceLayout->addWidget(instanceEditorPanel,6);
    instancesLayout->addWidget(instanceWorkspace,1);
    instanceTable_->setParent(instancesPage);instanceTable_->hide();
    connect(instanceSearch,&QLineEdit::textChanged,this,[this](const QString& query){
        if(instanceSearch_)instanceSearch_->setText(query);
        applyTableFilter(instanceTable_,query);
        refreshInstances();
    });
    connect(instanceListWidget_,&QListWidget::currentItemChanged,this,[this](QListWidgetItem* current){
        if(!current||!instanceTable_)return;
        const QUuid id(current->data(Qt::UserRole).toString());
        for(int row=0;row<instanceTable_->rowCount();++row){
            if(instanceTable_->item(row,0)&&QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString())==id){
                instanceTable_->setCurrentCell(row,0);instanceTable_->selectRow(row);break;
            }
        }
        refreshInstanceDetails();
    });
    connect(instanceListWidget_,&QWidget::customContextMenuRequested,this,[this](const QPoint& point){
        auto* item=instanceListWidget_?instanceListWidget_->itemAt(point):nullptr;if(!item)return;
        const QUuid id(item->data(Qt::UserRole).toString());const Instance* instance=registry_.find(id);if(!instance)return;
        for(int row=0;row<instanceTable_->rowCount();++row)
            if(instanceTable_->item(row,0)&&QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString())==id){instanceTable_->setCurrentCell(row,0);instanceTable_->selectRow(row);break;}
        QMenu menu(this);const auto actions=ui::addInstanceContextActions(menu,*instance);
        const auto* chosen=menu.exec(instanceListWidget_->viewport()->mapToGlobal(point));if(!chosen)return;
        if(chosen==actions.start)startSelectedInstance();else if(chosen==actions.stop)stopSelectedInstance();
        else if(chosen==actions.restart)restartSelectedInstance();else if(chosen==actions.edit)editSelectedInstance();
        else if(chosen==actions.duplicate)duplicateSelectedInstance();else if(chosen==actions.logs)viewSelectedInstanceLogs();
        else if(chosen==actions.dnsRouting)editDnsRouting();else if(chosen==actions.autoStart)toggleAutoStart();
        else if(chosen==actions.remove)removeSelectedInstance();
    });
    connect(instanceTable_,&QTableWidget::currentCellChanged,this,[this](int,int,int,int){refreshInstanceDetails();});
    instanceSearch_=instanceSearch;
    workspaceTabs_->addTab(instancesPage,QStringLiteral("Instances"));

    // Profile overview page gives the user a workspace-level view in addition
    // to the individual profile tabs (servers and subscriptions).
    auto* profilesPage=new QWidget(workspaceTabs_);auto* profilesLayout=new QVBoxLayout(profilesPage);
    profilesLayout->setContentsMargins(28,32,28,32);profilesLayout->setSpacing(12);
    auto* profilesHeading=new QHBoxLayout;auto* profilesTitle=new QLabel(QStringLiteral("Profile Manager"),profilesPage);
    profilesTitle->setStyleSheet(QStringLiteral("font-size:26px;font-weight:700;color:palette(window-text);"));
    profilesHeading->addWidget(profilesTitle);profilesHeading->addStretch();
    auto* profileSearch=new QLineEdit(profilesPage);profileSearch->setObjectName(QStringLiteral("profileSearch"));
    profileSearch->setClearButtonEnabled(true);profileSearch->setMaximumWidth(280);profileSearch->setPlaceholderText(QStringLiteral("Search Profiles…"));
    profilesHeading->addWidget(profileSearch);
    auto* addProfilePageButton=new QPushButton(QStringLiteral("+ New Profile"),profilesPage);
    connect(addProfilePageButton,&QPushButton::clicked,this,[this]{addProfile();});profilesHeading->addWidget(addProfilePageButton);
    profilesLayout->addLayout(profilesHeading);
    auto* profileCardsScroll=new QScrollArea(profilesPage);
    profileCardsScroll->setObjectName(QStringLiteral("profileCardsScroll"));
    profileCardsScroll->setWidgetResizable(true);profileCardsScroll->setFrameShape(QFrame::NoFrame);
    profileCardsScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* profileCardsHost=new QWidget(profileCardsScroll);
    profilesCardsGrid_=new QGridLayout(profileCardsHost);
    profilesCardsGrid_->setContentsMargins(1,1,6,1);
    profilesCardsGrid_->setHorizontalSpacing(12);profilesCardsGrid_->setVerticalSpacing(12);
    profileCardsScroll->setWidget(profileCardsHost);
    profilesLayout->addWidget(profileCardsScroll,1);

    // Keep the table as the selection model used by existing profile actions;
    // the visible UI is the reference-style card grid.
    profilesOverviewTable_=new QTableWidget(profilesPage);profilesOverviewTable_->setColumnCount(3);
    profilesOverviewTable_->setHorizontalHeaderLabels({QStringLiteral("Profile"),QStringLiteral("Servers"),QStringLiteral("Subscriptions")});
    profilesOverviewTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    profilesOverviewTable_->verticalHeader()->hide();profilesOverviewTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    profilesOverviewTable_->setSelectionMode(QAbstractItemView::SingleSelection);profilesOverviewTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    profilesOverviewTable_->hide();
    connect(profileSearch,&QLineEdit::textChanged,this,[this](const QString& query){applyTableFilter(profilesOverviewTable_,query);refreshInstances();});
    connect(profilesOverviewTable_,&QTableWidget::cellDoubleClicked,this,[this](int row,int){
        if(row<0||!profilesOverviewTable_->item(row,0))return;
        const QString id=profilesOverviewTable_->item(row,0)->data(Qt::UserRole).toString();
        for(int i=10;i<workspaceTabs_->count();++i)if(workspaceTabs_->widget(i)->property("profileId").toString()==id){workspaceTabs_->setCurrentIndex(i);return;}
    });
    auto* profileActions=new QHBoxLayout;
    auto* openProfileButton=new QPushButton(QStringLiteral("Open Profile"),profilesPage);
    auto* duplicateProfileButton=new QPushButton(QStringLiteral("Duplicate"),profilesPage);
    auto* editProfileButton=new QPushButton(QStringLiteral("Edit"),profilesPage);
    auto* deleteProfileButton=new QPushButton(QStringLiteral("Delete"),profilesPage);
    profileActions->addWidget(openProfileButton);profileActions->addWidget(duplicateProfileButton);
    profileActions->addWidget(editProfileButton);profileActions->addWidget(deleteProfileButton);profileActions->addStretch();
    profilesLayout->addLayout(profileActions);
    connect(openProfileButton,&QPushButton::clicked,this,[this]{const int row=profilesOverviewTable_->currentRow();if(row<0)return;const QString id=profilesOverviewTable_->item(row,0)->data(Qt::UserRole).toString();for(int i=0;i<workspaceTabs_->count();++i)if(workspaceTabs_->widget(i)->property("profileId").toString()==id){workspaceTabs_->setCurrentIndex(i);return;}});
    const auto activateProfileSelection=[this]{
        const int row=profilesOverviewTable_?profilesOverviewTable_->currentRow():-1;
        if(row<0||!profilesOverviewTable_->item(row,0))return false;
        const QString id=profilesOverviewTable_->item(row,0)->data(Qt::UserRole).toString();
        for(int i=10;i<workspaceTabs_->count();++i)if(workspaceTabs_->widget(i)->property("profileId").toString()==id){workspaceTabs_->setCurrentIndex(i);return true;}
        return false;
    };
    connect(duplicateProfileButton,&QPushButton::clicked,this,[this,activateProfileSelection]{if(activateProfileSelection())duplicateSelectedProfile();});
    connect(editProfileButton,&QPushButton::clicked,this,[this,activateProfileSelection]{if(activateProfileSelection())editSelectedProfile();});
    connect(deleteProfileButton,&QPushButton::clicked,this,[this,activateProfileSelection]{if(activateProfileSelection())deleteSelectedProfile();});
    profilesOverviewTable_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(profilesOverviewTable_,&QWidget::customContextMenuRequested,this,[this,activateProfileSelection](const QPoint& point){const int row=profilesOverviewTable_->rowAt(point.y());if(row<0)return;profilesOverviewTable_->setCurrentCell(row,0);profilesOverviewTable_->selectRow(row);QMenu menu(this);const QUuid contextProfileId(profilesOverviewTable_->item(row,0)->data(Qt::UserRole).toString());const auto capabilities=profileContextCapabilities(profileRepository_.get(),contextProfileId);const auto actions=ui::addProfileContextActions(menu,capabilities.first,capabilities.second);const auto* chosen=menu.exec(profilesOverviewTable_->viewport()->mapToGlobal(point));if(chosen==actions.open){const int r=profilesOverviewTable_->currentRow();const QString id=profilesOverviewTable_->item(r,0)->data(Qt::UserRole).toString();for(int i=0;i<workspaceTabs_->count();++i)if(workspaceTabs_->widget(i)->property("profileId").toString()==id){workspaceTabs_->setCurrentIndex(i);break;}}else if(chosen&&activateProfileSelection()){if(chosen==actions.duplicate)duplicateSelectedProfile();else if(chosen==actions.rename)editSelectedProfile();else if(chosen==actions.remove)deleteSelectedProfile();else if(chosen==actions.addServer)addServer();else if(chosen==actions.refreshSubscriptions)refreshSubscriptions();else if(chosen==actions.testServers)testAllServerLatencies(activeProfileId());else if(chosen==actions.testTunnels)testAllServerTunnels(activeProfileId());}});
    workspaceTabs_->addTab(profilesPage,QStringLiteral("Profiles"));

    // Proxy Chain is a first-class workspace; the existing builder performs
    // validation and persistence for the selected Instance.
    auto* chainPage=new QWidget(workspaceTabs_);auto* chainLayout=new QVBoxLayout(chainPage);
    chainLayout->setContentsMargins(28,32,28,32);chainLayout->setSpacing(12);
    auto* chainTitle=new QLabel(QStringLiteral("Proxy Chain Builder"),chainPage);
    chainTitle->setStyleSheet(QStringLiteral("font-size:26px;font-weight:700;color:palette(window-text);"));chainLayout->addWidget(chainTitle);
    auto* chainIntro=new QLabel(QStringLiteral("Create a reusable Chain server entry in the selected Profile. Open this editor from Add → Server → Proxy Chain or edit an existing Chain row."),chainPage);
    chainIntro->setWordWrap(true);chainIntro->setStyleSheet(QStringLiteral("color:palette(text);"));chainLayout->addWidget(chainIntro);
    chainSummary_=new QLabel(QStringLiteral("Select an Instance to inspect its current route."),chainPage);
    chainSummary_->setObjectName(QStringLiteral("chainSummary"));chainSummary_->setWordWrap(true);
    chainSummary_->setMinimumHeight(110);chainSummary_->setAlignment(Qt::AlignTop|Qt::AlignLeft);
    chainSummary_->setStyleSheet(QStringLiteral("background:palette(base);color:palette(text);border:1px solid palette(mid);border-radius:8px;padding:14px;"));
    chainLayout->addWidget(chainSummary_);chainLayout->addStretch();
    chainNodesList_=new QListWidget(chainPage);chainNodesList_->setDragDropMode(QAbstractItemView::InternalMove);
    chainNodesList_->setDefaultDropAction(Qt::MoveAction);chainNodesList_->setMinimumHeight(260);
    chainLayout->addWidget(chainNodesList_,1);
    auto* chainActions=new QHBoxLayout;
    auto* reloadChainButton=new QPushButton(QStringLiteral("Reload available nodes"),chainPage);
    auto* saveChainButton=new QPushButton(QStringLiteral("Save Chain to selected Profile"),chainPage);
    saveChainButton->setObjectName(QStringLiteral("primaryButton"));
    connect(reloadChainButton,&QPushButton::clicked,this,[this,chainPage]{buildChain(QUuid(chainPage->property("editingChainId").toString()));});
    connect(saveChainButton,&QPushButton::clicked,this,[this]{saveChainFromPage();});
    chainActions->addWidget(reloadChainButton);chainActions->addStretch();chainActions->addWidget(saveChainButton);
    chainLayout->addLayout(chainActions);
    workspaceTabs_->addTab(chainPage,QStringLiteral("Proxy Chain"));workspaceTabs_->tabBar()->setTabVisible(3,false);

    // Core Manager overview with actual detected executable paths and actions.
    auto* coresPage=new QWidget(workspaceTabs_);auto* coresLayout=new QVBoxLayout(coresPage);
    coresLayout->setContentsMargins(28,32,28,32);coresLayout->setSpacing(12);
    auto* coresTitle=new QLabel(QStringLiteral("Core Manager"),coresPage);
    coresTitle->setStyleSheet(QStringLiteral("font-size:26px;font-weight:700;color:palette(window-text);"));coresLayout->addWidget(coresTitle);
    auto addCorePanel=[&](const QString& name,const QString& version,const QString& path){
        auto* card=new QFrame(coresPage);card->setObjectName(QStringLiteral("summaryCard"));
        auto* layout=new QVBoxLayout(card);layout->setContentsMargins(16,14,16,14);layout->setSpacing(7);
        auto* title=new QLabel(name,card);title->setStyleSheet(QStringLiteral("font-size:14px;font-weight:700;"));
        const bool installed=!path.isEmpty();
        auto* versionLabel=new QLabel(installed?QStringLiteral("Detected"):QStringLiteral("Not installed"),card);
        versionLabel->setObjectName(name.startsWith(QStringLiteral("Xray"))?QStringLiteral("coreXrayState"):QStringLiteral("coreSingBoxState"));
        versionLabel->setStyleSheet(installed?QStringLiteral("color:#72c98d;"):QStringLiteral("color:#d5a85a;"));
        auto* pathLabel=new QLabel(installed?path:QStringLiteral("Executable not detected"),card);
        pathLabel->setObjectName(name.startsWith(QStringLiteral("Xray"))?QStringLiteral("coreXrayPath"):QStringLiteral("coreSingBoxPath"));
        pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);pathLabel->setWordWrap(true);pathLabel->setStyleSheet(QStringLiteral("color:palette(text);font-size:10px;"));
        layout->addWidget(title);layout->addWidget(versionLabel);layout->addWidget(pathLabel);coresLayout->addWidget(card);
    };
    const QString appDir=QCoreApplication::applicationDirPath();
    addCorePanel(QStringLiteral("Xray-core"),QStringLiteral("Primary runtime"),XrayAdapter().findExecutable(appDir));
    addCorePanel(QStringLiteral("sing-box"),QStringLiteral("Additional runtime"),SingBoxAdapter().findExecutable(appDir));
    auto* manageCoreButton=new QPushButton(QStringLiteral("Manage, install or validate cores…"),coresPage);
    manageCoreButton->setObjectName(QStringLiteral("primaryButton"));
    connect(manageCoreButton,&QPushButton::clicked,this,[this]{manageCores();});coresLayout->addWidget(manageCoreButton,0,Qt::AlignLeft);
    coresLayout->addStretch();workspaceTabs_->addTab(coresPage,QStringLiteral("Core Manager"));

    // Traffic Monitor presents per-Instance counters in a dedicated view.
    auto* trafficPage=new QWidget(workspaceTabs_);auto* trafficLayout=new QVBoxLayout(trafficPage);
    trafficLayout->setContentsMargins(28,32,28,32);trafficLayout->setSpacing(12);
    auto* trafficHeading=new QHBoxLayout;auto* trafficTitle=new QLabel(QStringLiteral("Traffic Monitor"),trafficPage);
    trafficTitle->setStyleSheet(QStringLiteral("font-size:26px;font-weight:700;color:palette(window-text);"));
    trafficHeading->addWidget(trafficTitle);trafficHeading->addStretch();
    auto* trafficSearch=new QLineEdit(trafficPage);trafficSearch->setObjectName(QStringLiteral("trafficSearch"));trafficSearch->setClearButtonEnabled(true);trafficSearch->setMaximumWidth(260);
    trafficSearch->setPlaceholderText(QStringLiteral("Filter Instances…"));trafficHeading->addWidget(trafficSearch);
    auto* trafficRefreshButton=new QPushButton(QStringLiteral("Refresh now"),trafficPage);
    connect(trafficRefreshButton,&QPushButton::clicked,this,[this]{pollTrafficStats();});trafficHeading->addWidget(trafficRefreshButton);
    trafficLayout->addLayout(trafficHeading);
    auto* trafficInfo=new QLabel(QStringLiteral("Live Xray statistics API throughput, sampled every three seconds and shown per Instance."),trafficPage);
    trafficInfo->setStyleSheet(QStringLiteral("color:palette(text);"));trafficLayout->addWidget(trafficInfo);
    auto* trafficLegend=new QHBoxLayout;
    auto* trafficChartTitle=new QLabel(QStringLiteral("LIVE BANDWIDTH · KB/S"),trafficPage);
    trafficChartTitle->setStyleSheet(QStringLiteral("font-size:10px;font-weight:700;color:palette(text);"));
    auto* trafficDownloadLegend=new QLabel(QStringLiteral("● Download"),trafficPage);trafficDownloadLegend->setStyleSheet(QStringLiteral("color:#55c77a;font-size:10px;"));
    auto* trafficUploadLegend=new QLabel(QStringLiteral("● Upload"),trafficPage);trafficUploadLegend->setStyleSheet(QStringLiteral("color:#63a7f5;font-size:10px;"));
    trafficLegend->addWidget(trafficChartTitle);trafficLegend->addStretch();trafficLegend->addWidget(trafficDownloadLegend);trafficLegend->addWidget(trafficUploadLegend);
    trafficLayout->addLayout(trafficLegend);
    auto* trafficChart=new BandwidthChart(trafficPage);trafficChart->setObjectName(QStringLiteral("trafficChart"));
    trafficChart->setStyleSheet(QStringLiteral("border:1px solid palette(mid);border-radius:8px;"));trafficLayout->addWidget(trafficChart);
    trafficTable_=new QTableWidget(trafficPage);trafficTable_->setColumnCount(5);
    trafficTable_->setHorizontalHeaderLabels({QStringLiteral("Instance"),QStringLiteral("State"),QStringLiteral("Upload KB/s"),QStringLiteral("Download KB/s"),QStringLiteral("Session total")});
    trafficTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);trafficTable_->verticalHeader()->hide();
    trafficTable_->setSelectionBehavior(QAbstractItemView::SelectRows);trafficTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    connect(trafficSearch,&QLineEdit::textChanged,this,[this](const QString& query){applyTableFilter(trafficTable_,query);});
    connect(trafficTable_,&QTableWidget::cellDoubleClicked,this,[this](int row,int){
        if(row<0||row>=trafficTable_->rowCount()||!trafficTable_->item(row,0))return;
        const QString id=trafficTable_->item(row,0)->data(Qt::UserRole).toString();
        for(int i=0;i<instanceTable_->rowCount();++i)if(instanceTable_->item(i,0)->data(Qt::UserRole).toString()==id){instanceTable_->setCurrentCell(i,0);workspaceTabs_->setCurrentIndex(1);return;}
    });
    trafficLayout->addWidget(trafficTable_,1);workspaceTabs_->addTab(trafficPage,QStringLiteral("Traffic Monitor"));

    // Logs is a persistent workspace with Instance selection, refresh and export.
    auto* logsPage=new QWidget(workspaceTabs_);auto* logsLayout=new QVBoxLayout(logsPage);
    logsLayout->setContentsMargins(28,32,28,32);logsLayout->setSpacing(12);
    auto* logsHeading=new QHBoxLayout;auto* logsTitle=new QLabel(QStringLiteral("Logs"),logsPage);
    logsTitle->setStyleSheet(QStringLiteral("font-size:26px;font-weight:700;color:palette(window-text);"));logsHeading->addWidget(logsTitle);logsHeading->addStretch();
    logsInstanceSelector_=new QComboBox(logsPage);logsInstanceSelector_->setMinimumWidth(210);logsHeading->addWidget(logsInstanceSelector_);
    auto* refreshLogsButton=new QPushButton(QStringLiteral("Refresh"),logsPage);
    auto* exportLogsButton=new QPushButton(QStringLiteral("Export…"),logsPage);
    auto* clearLogsButton=new QPushButton(QStringLiteral("Clear view"),logsPage);
    auto* logsSearch=new QLineEdit(logsPage);logsSearch->setClearButtonEnabled(true);logsSearch->setMaximumWidth(220);
    logsSearch->setPlaceholderText(QStringLiteral("Find in logs…"));
    auto* findLogButton=new QPushButton(QStringLiteral("Find next"),logsPage);
    auto* pauseLogs=new QCheckBox(QStringLiteral("Pause"),logsPage);
    logsHeading->addWidget(logsSearch);logsHeading->addWidget(findLogButton);
    logsHeading->addWidget(pauseLogs);logsHeading->addWidget(refreshLogsButton);logsHeading->addWidget(exportLogsButton);logsHeading->addWidget(clearLogsButton);
    logsLayout->addLayout(logsHeading);
    auto* levelFiltersRow=new QHBoxLayout;
    levelFiltersRow->addWidget(new QLabel(QStringLiteral("LEVELS"),logsPage));
    QList<QCheckBox*> logLevelFilters;
    for(const QString& level:{QStringLiteral("TRACE"),QStringLiteral("DEBUG"),QStringLiteral("INFO"),QStringLiteral("WARN"),QStringLiteral("ERROR")}){
        auto* filter=new QCheckBox(level,logsPage);filter->setChecked(true);logLevelFilters.append(filter);levelFiltersRow->addWidget(filter);
    }
    levelFiltersRow->addStretch();logsLayout->addLayout(levelFiltersRow);
    logsTabs_=new QTabWidget(logsPage);logsTabs_->setObjectName(QStringLiteral("logsTabs"));
    logsViewer_=new QPlainTextEdit(logsTabs_);logsViewer_->setReadOnly(true);logsViewer_->setLineWrapMode(QPlainTextEdit::NoWrap);
    accessLogsViewer_=new QPlainTextEdit(logsTabs_);accessLogsViewer_->setReadOnly(true);accessLogsViewer_->setLineWrapMode(QPlainTextEdit::NoWrap);
    appLogsViewer_=new QPlainTextEdit(logsTabs_);appLogsViewer_->setReadOnly(true);appLogsViewer_->setLineWrapMode(QPlainTextEdit::NoWrap);
    logsTabs_->addTab(logsViewer_,QStringLiteral("Core output"));
    logsTabs_->addTab(accessLogsViewer_,QStringLiteral("Access log"));
    logsTabs_->addTab(appLogsViewer_,QStringLiteral("CoreDeck events"));
    logsLayout->addWidget(logsTabs_,1);workspaceTabs_->addTab(logsPage,QStringLiteral("Logs"));
    const auto currentLogViewer=[this]()->QPlainTextEdit*{
        return logsTabs_?qobject_cast<QPlainTextEdit*>(logsTabs_->currentWidget()):logsViewer_;
    };
    const auto refreshLogView=[this,logLevelFilters]{
        if(!logsTabs_)return;
        const int tab=logsTabs_->currentIndex();
        const QUuid id=logsInstanceSelector_?QUuid(logsInstanceSelector_->currentData().toString()):QUuid();
        QString path;
        if(tab==0||tab==1){
            if(id.isNull()){
                if(auto* viewer=qobject_cast<QPlainTextEdit*>(logsTabs_->currentWidget()))viewer->setPlainText(QStringLiteral("Select an Instance to view its logs."));
                return;
            }
            path=StoragePaths::instanceDirectory(id)+(tab==0?QStringLiteral("/core.log"):QStringLiteral("/access.log"));
        }else path=StoragePaths::dataDirectory()+QStringLiteral("/coredeck.log");
        auto* viewer=qobject_cast<QPlainTextEdit*>(logsTabs_->currentWidget());if(!viewer)return;
        QFile file(path);
        if(!file.open(QIODevice::ReadOnly|QIODevice::Text)){
            viewer->setPlainText(tab==1?QStringLiteral("No access log file exists for this Instance. Enable access logging in its core configuration to populate this view.")
                :tab==2?QStringLiteral("No CoreDeck events have been recorded yet."):QStringLiteral("No log output has been recorded for this Instance yet."));
            return;
        }
        QByteArray bytes=file.readAll();if(bytes.size()>2*1024*1024)bytes=bytes.right(2*1024*1024);
        const QString raw=QString::fromUtf8(bytes);
        QStringList filtered;
        for(const QString& line:raw.split(QLatin1Char('\n'))){
            bool hasLevel=false,accepted=true;
            for(auto* filter:logLevelFilters){
                const QString marker=QStringLiteral("[")+filter->text()+QStringLiteral("]");
                if(line.contains(marker,Qt::CaseInsensitive)){hasLevel=true;accepted=filter->isChecked();break;}
            }
            if(!hasLevel||accepted)filtered.append(line);
        }
        viewer->setPlainText(filtered.join(QLatin1Char('\n')));
        auto cursor=viewer->textCursor();cursor.movePosition(QTextCursor::End);viewer->setTextCursor(cursor);
    };
    auto* logsRefreshTimer=new QTimer(this);logsRefreshTimer->setInterval(2000);
    connect(logsRefreshTimer,&QTimer::timeout,this,refreshLogView);logsRefreshTimer->start();
    connect(pauseLogs,&QCheckBox::toggled,this,[logsRefreshTimer](bool paused){if(paused)logsRefreshTimer->stop();else logsRefreshTimer->start();});
    connect(refreshLogsButton,&QPushButton::clicked,this,refreshLogView);
    connect(logsTabs_,&QTabWidget::currentChanged,this,[refreshLogView](int){refreshLogView();});
    connect(logsInstanceSelector_,qOverload<int>(&QComboBox::currentIndexChanged),this,[refreshLogView](int){refreshLogView();});
    for(auto* filter:logLevelFilters)connect(filter,&QCheckBox::toggled,this,[refreshLogView](bool){refreshLogView();});
    connect(exportLogsButton,&QPushButton::clicked,this,[this,currentLogViewer]{
        auto* viewer=currentLogViewer();if(!viewer)return;
        const QString path=QFileDialog::getSaveFileName(this,QStringLiteral("Export logs"),QStringLiteral("CoreDeck-logs.txt"),QStringLiteral("Text files (*.txt)"));
        if(path.isEmpty())return;QSaveFile file(path);const QByteArray bytes=viewer->toPlainText().toUtf8();
        if(!file.open(QIODevice::WriteOnly|QIODevice::Text)||file.write(bytes)!=bytes.size()||!file.commit())QMessageBox::warning(this,QStringLiteral("Export failed"),file.errorString());
    });
    connect(clearLogsButton,&QPushButton::clicked,this,[currentLogViewer]{if(auto* viewer=currentLogViewer())viewer->clear();});
    connect(findLogButton,&QPushButton::clicked,this,[currentLogViewer,logsSearch]{
        auto* viewer=currentLogViewer();if(!viewer||logsSearch->text().isEmpty())return;
        if(!viewer->find(logsSearch->text())){auto cursor=viewer->textCursor();cursor.movePosition(QTextCursor::Start);viewer->setTextCursor(cursor);viewer->find(logsSearch->text());}
    });
    connect(logsSearch,&QLineEdit::returnPressed,findLogButton,&QPushButton::click);


    auto* shell=new QWidget(this);auto* rootLayout=new QVBoxLayout(shell);
    rootLayout->setContentsMargins(0,0,0,0);rootLayout->setSpacing(0);
    auto* appHeader=new QFrame(shell);appHeader->setObjectName(QStringLiteral("appHeader"));
    auto* appHeaderLayout=new QHBoxLayout(appHeader);appHeaderLayout->setContentsMargins(20,8,20,8);appHeaderLayout->setSpacing(12);appHeader->setMinimumHeight(56);appHeader->setMaximumHeight(56);
    auto* brandMark=new QLabel(QStringLiteral("◆"),appHeader);brandMark->setAlignment(Qt::AlignCenter);
    brandMark->setFixedSize(28,28);brandMark->setStyleSheet(QStringLiteral("background:#5B8CFF;color:#0B0E13;border-radius:8px;font-size:16px;font-weight:800;"));
    auto* brandName=new QLabel(QStringLiteral("CoreDeck"),appHeader);brandName->setStyleSheet(QStringLiteral("font-size:13px;font-weight:750;color:palette(window-text);"));
    auto* brandVersion=new QLabel(QStringLiteral("v%1  ·  Multi-Instance Engine").arg(QCoreApplication::applicationVersion()),appHeader);brandVersion->setStyleSheet(QStringLiteral("font-size:10px;color:palette(text);background:palette(alternate-base);border:1px solid palette(mid);border-radius:4px;padding:4px 7px;"));
    appHeaderLayout->addWidget(brandMark);appHeaderLayout->addWidget(brandName);appHeaderLayout->addWidget(brandVersion);appHeaderLayout->addStretch();
    focusedInstanceHeader_=new QLabel(QStringLiteral("●  Focused: —"),appHeader);focusedInstanceHeader_->setObjectName(QStringLiteral("focusedInstanceHeader"));
    focusedInstanceHeader_->setStyleSheet(QStringLiteral("font-size:10px;color:palette(text);background:palette(base);border:1px solid palette(mid);border-radius:12px;padding:5px 12px;"));
    appHeaderLayout->addWidget(focusedInstanceHeader_);rootLayout->addWidget(appHeader);
    auto* body=new QWidget(shell);auto* shellLayout=new QHBoxLayout(body);
    shellLayout->setContentsMargins(0,0,0,0);shellLayout->setSpacing(0);
    auto* sidebar=new QFrame(body);sidebar->setObjectName(QStringLiteral("coredeckSidebar"));sidebar->setFixedWidth(240);sidebar->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Expanding);
    auto* sidebarLayout=new QVBoxLayout(sidebar);sidebarLayout->setContentsMargins(10,12,10,12);sidebarLayout->setSpacing(8);
    auto* activeCard=new QFrame(sidebar);activeCard->setObjectName(QStringLiteral("activeInstanceCard"));
    auto* activeLayout=new QVBoxLayout(activeCard);activeLayout->setContentsMargins(11,10,11,11);activeLayout->setSpacing(8);
    auto* activeHeading=new QHBoxLayout;
    auto* activeCaption=new QLabel(QStringLiteral("FOCUSED INSTANCE"),activeCard);
    activeCaption->setStyleSheet(QStringLiteral("font-size:10px;font-weight:700;color:palette(text);"));
    activeInstanceStatus_=new QLabel(QStringLiteral("STOPPED"),activeCard);activeInstanceStatus_->setObjectName(QStringLiteral("activeInstanceStatus"));
    activeInstanceStatus_->setStyleSheet(QStringLiteral("font-size:9px;font-weight:700;color:palette(text);"));
    activeHeading->addWidget(activeCaption);activeHeading->addStretch();activeHeading->addWidget(activeInstanceStatus_);activeLayout->addLayout(activeHeading);
    activeInstanceSelector_=new QComboBox(activeCard);activeInstanceSelector_->setObjectName(QStringLiteral("activeInstanceSelector"));
    activeInstanceSelector_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);activeInstanceSelector_->setMinimumContentsLength(16);
    activeLayout->addWidget(activeInstanceSelector_);
    activeInstanceMeta_=new QLabel(QStringLiteral("SOCKS: —     HTTP: —"),activeCard);
    activeInstanceMeta_->setStyleSheet(QStringLiteral("font-size:10px;color:palette(text);"));activeLayout->addWidget(activeInstanceMeta_);
    auto* activeButtons=new QHBoxLayout;
    auto* activeStart=new QPushButton(QStringLiteral("Start"),activeCard);
    auto* activeStop=new QPushButton(QStringLiteral("Stop"),activeCard);
    auto* activeRestart=new QPushButton(activeCard);activeRestart->setObjectName(QStringLiteral("focusedRestartButton"));
    activeRestart->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));activeRestart->setMaximumWidth(36);
    activeRestart->setToolTip(QStringLiteral("Restart focused Instance"));activeRestart->setAccessibleName(QStringLiteral("Restart focused Instance"));
    activeButtons->addWidget(activeStart,1);activeButtons->addWidget(activeStop,1);activeButtons->addWidget(activeRestart);activeLayout->addLayout(activeButtons);
    sidebarLayout->addWidget(activeCard);
    connect(activeInstanceSelector_,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int index){
        if(index<0||!instanceTable_)return;const QUuid id(activeInstanceSelector_->itemData(index).toString());
        for(int row=0;row<instanceTable_->rowCount();++row)if(QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString())==id){instanceTable_->setCurrentCell(row,0);break;}
    });
    connect(activeStart,&QPushButton::clicked,this,[this]{startSelectedInstance();});
    connect(activeStop,&QPushButton::clicked,this,[this]{stopSelectedInstance();});
    connect(activeRestart,&QPushButton::clicked,this,[this]{restartSelectedInstance();});
    auto addNavigationButton=[&](const QString& label,const QString& objectName,auto callback){
        auto* button=new QPushButton(label,sidebar);button->setObjectName(objectName);button->setProperty("navButton",true);button->setProperty("fullLabel",label);
        QStyle::StandardPixmap icon=QStyle::SP_FileIcon;
        if(objectName==QStringLiteral("navDashboard"))icon=QStyle::SP_ComputerIcon;
        else if(objectName==QStringLiteral("navInstances"))icon=QStyle::SP_FileDialogListView;
        else if(objectName==QStringLiteral("navProfiles"))icon=QStyle::SP_DirIcon;
        else if(objectName==QStringLiteral("navCoreManager"))icon=QStyle::SP_DriveHDIcon;
        else if(objectName==QStringLiteral("navTraffic"))icon=QStyle::SP_ComputerIcon;
        else if(objectName==QStringLiteral("navLogs"))icon=QStyle::SP_FileDialogContentsView;
        else if(objectName==QStringLiteral("navSettings"))icon=QStyle::SP_FileDialogDetailedView;
        else if(objectName==QStringLiteral("navConfigEditor"))icon=QStyle::SP_FileDialogDetailedView;
        else if(objectName==QStringLiteral("navAppearance"))icon=QStyle::SP_DesktopIcon;
        button->setIcon(style()->standardIcon(icon));button->setIconSize(QSize(16,16));button->setCursor(Qt::PointingHandCursor);button->setMinimumHeight(38);
        connect(button,&QPushButton::clicked,this,[this,sidebar,button,callback]{
            for(auto* item:sidebar->findChildren<QPushButton*>()){
                if(!item->property("navButton").toBool())continue;
                item->setProperty("active",item==button);
                item->style()->unpolish(item);item->style()->polish(item);item->update();
            }
            callback();
        });
        button->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(button,&QWidget::customContextMenuRequested,this,[this,button](const QPoint& point){
            const QString section=button->objectName();QMenu menu(this);
            QAction* add=nullptr;QAction* startAll=nullptr;QAction* stopAll=nullptr;QAction* open=nullptr;QAction* settings=nullptr;
            if(section==QStringLiteral("navDashboard")||section==QStringLiteral("navInstances")){
                add=menu.addAction(QStringLiteral("New Instance…"));menu.addSeparator();startAll=menu.addAction(QStringLiteral("Start All"));stopAll=menu.addAction(QStringLiteral("Stop All"));
            }else if(section==QStringLiteral("navProfiles")){
                add=menu.addAction(QStringLiteral("New Profile…"));open=menu.addAction(QStringLiteral("Open Profile Manager"));
            }else if(section==QStringLiteral("navSettings")){
                settings=menu.addAction(QStringLiteral("Open Settings"));open=menu.addAction(QStringLiteral("Open Core Manager"));
            }
            const auto* chosen=menu.exec(button->mapToGlobal(point));if(!chosen)return;
            if(chosen==add){if(section==QStringLiteral("navDashboard")||section==QStringLiteral("navInstances"))addInstance();else if(section==QStringLiteral("navProfiles"))addProfile();}
            else if(chosen==startAll)startAllInstances();else if(chosen==stopAll)stopAllInstances();
            else if(chosen==settings)workspaceTabs_->setCurrentIndex(7);
            else if(chosen==open)workspaceTabs_->setCurrentIndex(section==QStringLiteral("navSettings")?4:2);
        });
        sidebarLayout->addWidget(button);return button;
    };
    auto* runtimeHeading=new QLabel(QStringLiteral("RUNTIME"),sidebar);runtimeHeading->setObjectName(QStringLiteral("sidebarRuntimeHeading"));
    runtimeHeading->setStyleSheet(QStringLiteral("font-size:11px;font-weight:700;letter-spacing:1px;color:palette(text);padding:4px 8px 2px;"));
    sidebarLayout->addWidget(runtimeHeading);
    auto* dashboardNav=addNavigationButton(QStringLiteral("Dashboard"),QStringLiteral("navDashboard"),[this]{workspaceTabs_->setCurrentIndex(0);});
    auto* instancesNav=addNavigationButton(QStringLiteral("Instances  ▾"),QStringLiteral("navInstances"),[this]{workspaceTabs_->setCurrentIndex(1);if(instanceListWidget_)instanceListWidget_->setFocus();});
    auto* instanceSubmenu=new QListWidget(sidebar);instanceSubmenu->setObjectName(QStringLiteral("instancesSidebarSubmenu"));instanceSubmenu->setMaximumHeight(150);instanceSubmenu->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);instanceSubmenu->setStyleSheet(QStringLiteral("QListWidget{background:palette(base);border:1px solid palette(mid);border-radius:6px;padding:3px;}QListWidget::item{padding:6px 7px;border-radius:4px;color:palette(text);}QListWidget::item:selected{background:palette(highlight);color:palette(highlighted-text);}"));instanceSubmenu->hide();
    sidebarLayout->insertWidget(sidebarLayout->indexOf(instancesNav)+1,instanceSubmenu);
    QSettings sidebarState;
    instanceSubmenu->setVisible(sidebarState.value(QStringLiteral("ui/sidebar/instancesExpanded"),false).toBool());
    connect(instancesNav,&QPushButton::clicked,this,[this,instanceSubmenu]{
        if(auto* sidebar=findChild<QFrame*>(QStringLiteral("coredeckSidebar"));sidebar&&sidebar->property("compactMode").toBool())return;
        const bool expanded=!instanceSubmenu->isVisible();instanceSubmenu->setVisible(expanded);QSettings settings;settings.setValue(QStringLiteral("ui/sidebar/instancesExpanded"),expanded);
    });
    connect(instanceSubmenu,&QListWidget::itemClicked,this,[this](QListWidgetItem* item){const QUuid id(item->data(Qt::UserRole).toString());if(instanceSearch_&&!instanceSearch_->text().isEmpty())instanceSearch_->clear();for(int row=0;row<instanceTable_->rowCount();++row)if(instanceTable_->item(row,0)&&QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString())==id){
            workspaceTabs_->setCurrentIndex(1);instanceTable_->setCurrentCell(row,0);instanceTable_->selectRow(row);
            if(instanceListWidget_)for(int itemIndex=0;itemIndex<instanceListWidget_->count();++itemIndex)
                if(instanceListWidget_->item(itemIndex)->data(Qt::UserRole).toString()==id.toString(QUuid::WithoutBraces))instanceListWidget_->setCurrentRow(itemIndex);
            refreshInstanceDetails();return;
        }});
    instanceSubmenu->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(instanceSubmenu,&QWidget::customContextMenuRequested,this,[this,instanceSubmenu](const QPoint& point){
        auto* item=instanceSubmenu->itemAt(point);if(!item)return;const QUuid id(item->data(Qt::UserRole).toString());
        auto select=[this,id]{if(instanceSearch_&&!instanceSearch_->text().isEmpty())instanceSearch_->clear();for(int row=0;row<instanceTable_->rowCount();++row)if(instanceTable_->item(row,0)&&QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString())==id){workspaceTabs_->setCurrentIndex(1);instanceTable_->setCurrentCell(row,0);instanceTable_->selectRow(row);return true;}return false;};
        const Instance* instance=registry_.find(id);if(!instance)return;QMenu menu(this);
        const auto actions=ui::addInstanceContextActions(menu,*instance);
        auto* start=actions.start;auto* stop=actions.stop;auto* restart=actions.restart;auto* edit=actions.edit;auto* duplicate=actions.duplicate;auto* logs=actions.logs;auto* dns=actions.dnsRouting;auto* autoStart=actions.autoStart;auto* remove=actions.remove;
        const auto* chosen=menu.exec(instanceSubmenu->mapToGlobal(point));if(!chosen||!select())return;
        if(chosen==start)startSelectedInstance();else if(chosen==stop)stopSelectedInstance();else if(chosen==restart)restartSelectedInstance();else if(chosen==edit)editSelectedInstance();else if(chosen==duplicate)duplicateSelectedInstance();else if(chosen==logs)viewSelectedInstanceLogs();else if(chosen==dns)editDnsRouting();else if(chosen==autoStart)toggleAutoStart();else if(chosen==remove)removeSelectedInstance();
    });

    addNavigationButton(QStringLiteral("Traffic Monitor"),QStringLiteral("navTraffic"),[this]{workspaceTabs_->setCurrentIndex(5);pollTrafficStats();});
    addNavigationButton(QStringLiteral("Logs"),QStringLiteral("navLogs"),[this]{viewSelectedInstanceLogs();});
    auto* configureHeading=new QLabel(QStringLiteral("CONFIGURE"),sidebar);configureHeading->setObjectName(QStringLiteral("sidebarConfigureHeading"));
    configureHeading->setStyleSheet(QStringLiteral("font-size:11px;font-weight:700;letter-spacing:1px;color:palette(text);padding:10px 8px 2px;"));
    sidebarLayout->addWidget(configureHeading);
    auto* profilesNav=addNavigationButton(QStringLiteral("Profiles  ▾"),QStringLiteral("navProfiles"),[this]{workspaceTabs_->setCurrentIndex(2);});
    auto* profileSubmenu=new QListWidget(sidebar);profileSubmenu->setObjectName(QStringLiteral("profilesSidebarSubmenu"));profileSubmenu->setMaximumHeight(150);profileSubmenu->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);profileSubmenu->setStyleSheet(QStringLiteral("QListWidget{background:palette(base);border:1px solid palette(mid);border-radius:6px;padding:3px;}QListWidget::item{padding:6px 7px;border-radius:4px;color:palette(text);}QListWidget::item:selected{background:palette(highlight);color:palette(highlighted-text);}"));profileSubmenu->hide();
    sidebarLayout->insertWidget(sidebarLayout->indexOf(profilesNav)+1,profileSubmenu);
    profileSubmenu->setVisible(sidebarState.value(QStringLiteral("ui/sidebar/profilesExpanded"),false).toBool());
    connect(profilesNav,&QPushButton::clicked,this,[this,profileSubmenu]{
        if(auto* sidebar=findChild<QFrame*>(QStringLiteral("coredeckSidebar"));sidebar&&sidebar->property("compactMode").toBool())return;
        const bool expanded=!profileSubmenu->isVisible();profileSubmenu->setVisible(expanded);QSettings settings;settings.setValue(QStringLiteral("ui/sidebar/profilesExpanded"),expanded);
    });
    auto openProfileById=[this](const QUuid& id){for(int tab=0;tab<workspaceTabs_->count();++tab)if(QUuid(workspaceTabs_->widget(tab)->property("profileId").toString())==id){workspaceTabs_->setCurrentIndex(tab);return true;}return false;};
    connect(profileSubmenu,&QListWidget::itemClicked,this,[this,openProfileById](QListWidgetItem* item){openProfileById(QUuid(item->data(Qt::UserRole).toString()));});
    profileSubmenu->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(profileSubmenu,&QWidget::customContextMenuRequested,this,[this,profileSubmenu,openProfileById](const QPoint& point){
        auto* item=profileSubmenu->itemAt(point);if(!item)return;const QUuid id(item->data(Qt::UserRole).toString());QMenu menu(this);const auto capabilities=profileContextCapabilities(profileRepository_.get(),id);const auto actions=ui::addProfileContextActions(menu,capabilities.first,capabilities.second);
        const auto* chosen=menu.exec(profileSubmenu->mapToGlobal(point));if(!chosen||!openProfileById(id))return;
        if(chosen==actions.open)return;else if(chosen==actions.rename)editSelectedProfile();else if(chosen==actions.duplicate)duplicateSelectedProfile();else if(chosen==actions.addServer)addServer();else if(chosen==actions.refreshSubscriptions)refreshSubscriptions();else if(chosen==actions.testServers)testAllServerLatencies(id);else if(chosen==actions.testTunnels)testAllServerTunnels(id);else if(chosen==actions.remove)deleteSelectedProfile();
    });

    addNavigationButton(QStringLiteral("Config Editor"),QStringLiteral("navConfigEditor"),[this]{workspaceTabs_->setCurrentIndex(8);refreshConfigEditor();});
    addNavigationButton(QStringLiteral("Core Manager"),QStringLiteral("navCoreManager"),[this]{workspaceTabs_->setCurrentIndex(4);});
    auto* appHeading=new QLabel(QStringLiteral("APP"),sidebar);appHeading->setObjectName(QStringLiteral("sidebarAppHeading"));
    appHeading->setStyleSheet(QStringLiteral("font-size:11px;font-weight:700;letter-spacing:1px;color:palette(text);padding:10px 8px 2px;"));
    sidebarLayout->addWidget(appHeading);
    addNavigationButton(QStringLiteral("Settings"),QStringLiteral("navSettings"),[this]{workspaceTabs_->setCurrentIndex(7);});
    addNavigationButton(QStringLiteral("Appearance"),QStringLiteral("navAppearance"),[this]{workspaceTabs_->setCurrentIndex(9);});

    sidebarLayout->addStretch();
    auto* bulkButtons=new QHBoxLayout;
    auto* startAllButton=new QPushButton(QStringLiteral("Start All"),sidebar);startAllButton->setObjectName(QStringLiteral("sidebarStartAllButton"));
    auto* stopAllButton=new QPushButton(QStringLiteral("Stop All"),sidebar);stopAllButton->setObjectName(QStringLiteral("sidebarStopAllButton"));
    startAllButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));stopAllButton->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    startAllButton->setMinimumHeight(36);stopAllButton->setMinimumHeight(36);
    bulkButtons->addWidget(startAllButton);bulkButtons->addWidget(stopAllButton);sidebarLayout->addLayout(bulkButtons);
    auto* sidebarRunningCaption=new QLabel(QStringLiteral("0 / 0 instances running"),sidebar);
    sidebarRunningCaption->setObjectName(QStringLiteral("sidebarRunningCaption"));
    sidebarRunningCaption->setStyleSheet(QStringLiteral("font-size:10px;color:palette(text);padding:2px 4px;"));
    sidebarLayout->addWidget(sidebarRunningCaption);
    connect(startAllButton,&QPushButton::clicked,this,[this]{startAllInstances();});
    connect(stopAllButton,&QPushButton::clicked,this,[this]{stopAllInstances();});
    shellLayout->addWidget(sidebar);shellLayout->addWidget(workspaceTabs_,1);rootLayout->addWidget(body,1);setCentralWidget(shell);
    // The QML surface is hosted by QQuickView in main.cpp. This object keeps
    // the C++ runtime/backend and legacy data adapters alive without exposing
    // a second widget-based application window.
    QWidget* legacySurface = takeCentralWidget();
    if (legacySurface) { legacySurface->setParent(this); legacySurface->hide(); }
    menuBar()->hide();
    statusBar()->hide();
    auto* runningStatus=new QLabel(QStringLiteral("0/0 Instances Running"),statusBar());
    runningStatus->setObjectName(QStringLiteral("statusRunning"));statusBar()->addPermanentWidget(runningStatus);
    auto* trafficStatus=new QLabel(QStringLiteral("↑ 0 KB/s   ↓ 0 KB/s"),statusBar());
    trafficStatus->setObjectName(QStringLiteral("statusTraffic"));statusBar()->addPermanentWidget(trafficStatus);
    dashboardNav->setProperty("active",true);workspaceTabs_->setDocumentMode(true);if(auto* mainTabBar=workspaceTabs_->findChild<QTabBar*>())mainTabBar->hide();
    connect(workspaceTabs_,&QTabWidget::currentChanged,this,[this,sidebar](int index){
        int activeIndex=index;
        if(index==3||index>=10)activeIndex=2;
        for(auto* item:sidebar->findChildren<QPushButton*>()){
            if(!item->property("navButton").toBool())continue;
            const QString name=item->objectName();
            const bool active=(activeIndex==0&&name==QStringLiteral("navDashboard"))||
                (activeIndex==1&&name==QStringLiteral("navInstances"))||
                (activeIndex==2&&name==QStringLiteral("navProfiles"))||
                (activeIndex==4&&name==QStringLiteral("navCoreManager"))||
                (activeIndex==5&&name==QStringLiteral("navTraffic"))||
                (activeIndex==6&&name==QStringLiteral("navLogs"))||
                (activeIndex==7&&name==QStringLiteral("navSettings"))||
                (activeIndex==8&&name==QStringLiteral("navConfigEditor"))||
                (activeIndex==9&&name==QStringLiteral("navAppearance"));
            item->setProperty("active",active);item->style()->unpolish(item);item->style()->polish(item);item->update();
        }
        if(auto* submenu=sidebar->findChild<QListWidget*>(QStringLiteral("instancesSidebarSubmenu"))){
            submenu->clearSelection();
            if(index==1&&instanceTable_&&instanceTable_->currentRow()>=0&&instanceTable_->item(instanceTable_->currentRow(),0)){
                const QString selectedId=instanceTable_->item(instanceTable_->currentRow(),0)->data(Qt::UserRole).toString();
                for(int row=0;row<submenu->count();++row)if(submenu->item(row)->data(Qt::UserRole).toString()==selectedId){submenu->setCurrentRow(row);break;}
            }
        }
        if(auto* submenu=sidebar->findChild<QListWidget*>(QStringLiteral("profilesSidebarSubmenu"))){
            submenu->clearSelection();
            QUuid selectedProfile;
            if(index>=10&&workspaceTabs_->currentWidget())selectedProfile=QUuid(workspaceTabs_->currentWidget()->property("profileId").toString());
            else if(index==3&&workspaceTabs_->currentWidget())selectedProfile=QUuid(workspaceTabs_->currentWidget()->property("profileId").toString());
            if(!selectedProfile.isNull())for(int row=0;row<submenu->count();++row)if(submenu->item(row)->data(Qt::UserRole).toString()==selectedProfile.toString(QUuid::WithoutBraces)){submenu->setCurrentRow(row);break;}
        }
    });
    statusBar()->showMessage(QStringLiteral("Select a Profile server, then start the selected Instance."));
    refreshInstances();
    
    if(repository_){const QUuid last(repository_->setting(QStringLiteral("last_active_instance")));for(int row=0;row<instanceTable_->rowCount();++row)if(QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString())==last){instanceTable_->setCurrentCell(row,0);break;}}
    connect(instanceTable_,&QTableWidget::currentCellChanged,this,[this](int row,int,int,int){
        if(row<0||!instanceTable_->item(row,0))return;
        const QString id=instanceTable_->item(row,0)->data(Qt::UserRole).toString();
        if(repository_)repository_->setSetting(QStringLiteral("last_active_instance"),id);
        if(activeInstanceSelector_){const QSignalBlocker blocker(activeInstanceSelector_);activeInstanceSelector_->setCurrentIndex(activeInstanceSelector_->findData(id));}
        if(logsInstanceSelector_)logsInstanceSelector_->setCurrentIndex(logsInstanceSelector_->findData(id));
        const Instance* active=registry_.find(QUuid(id));
        if(focusedInstanceHeader_)focusedInstanceHeader_->setText(active?QStringLiteral("●  Focused: %1  ·  %2  ·  SOCKS:%3").arg(active->name,coreTypeName(active->coreType)).arg(active->socksPort):QStringLiteral("●  Focused: —"));
        if(activeInstanceMeta_)activeInstanceMeta_->setText(active?QStringLiteral("SOCKS:%1   HTTP:%2").arg(active->socksPort).arg(active->httpPort):QStringLiteral("SOCKS: —     HTTP: —"));
        if(activeInstanceStatus_){activeInstanceStatus_->setText(active?instanceStateName(active->state).toUpper():QStringLiteral("NO INSTANCE"));const QString color=active&&active->state==InstanceState::Running?QStringLiteral("#55c77a"):QStringLiteral("#9aa5b3");activeInstanceStatus_->setStyleSheet(QStringLiteral("font-size:9px;font-weight:700;color:%1;").arg(color));}
        if(auto* outbound=findChild<QLabel*>(QStringLiteral("activeOutboundValue"))){
            QString value=QStringLiteral("No server selected");
            if(active&&!active->chainServerIds.isEmpty())value=QStringLiteral("Proxy Chain · %1 hops").arg(active->chainServerIds.size());
            else if(active&&profileRepository_&&!active->serverId.isNull()){
                const auto nodes=profileRepository_->servers(active->profileId);
                const auto it=std::find_if(nodes.cbegin(),nodes.cend(),[&](const Server& server){return server.id==active->serverId;});
                if(it!=nodes.cend())value=it->name+QStringLiteral(" · ")+it->protocol;
            }
            outbound->setText(value);
        }
        if(auto* process=findChild<QLabel*>(QStringLiteral("activeProcessValue")))process->setText(active?instanceStateName(active->state):QStringLiteral("No active Instance"));
        if(auto* traffic=findChild<QLabel*>(QStringLiteral("activeTrafficValue"))){
            const auto totals=active?trafficCounters_.value(active->id):QPair<quint64,quint64>{0,0};
            traffic->setText(!active?QStringLiteral("No active Instance"):QStringLiteral("↑ %1 B     ↓ %2 B").arg(totals.first).arg(totals.second));
        }
        if(chainSummary_){
            if(!active)chainSummary_->setText(QStringLiteral("Select an Instance to inspect its current route."));
            else if(active->chainServerIds.isEmpty())chainSummary_->setText(QStringLiteral("%1 is using a single outbound server.").arg(active->name));
            else chainSummary_->setText(QStringLiteral("Instance: %1\n%2 ordered hops").arg(active->name).arg(active->chainServerIds.size()));
        }
    });
    QTimer::singleShot(0,this,[this]{for(const auto& item:registry_.all())if(item.autoStart)startInstance(item.id,false);});
    QTimer::singleShot(10000,this,[this]{refreshDueSubscriptions();});
    auto* subscriptionTimer=new QTimer(this);connect(subscriptionTimer,&QTimer::timeout,this,[this]{refreshDueSubscriptions();});subscriptionTimer->start(60000);auto* trafficTimer=new QTimer(this);connect(trafficTimer,&QTimer::timeout,this,[this]{pollTrafficStats();});trafficTimer->start(3000);
    auto* logsTimer=new QTimer(this);
    connect(logsTimer,&QTimer::timeout,this,[this]{
        if(!workspaceTabs_||workspaceTabs_->currentIndex()!=6||!logsViewer_||!logsInstanceSelector_)return;
        const QUuid id(logsInstanceSelector_->currentData().toString());if(id.isNull())return;
        QFile file(StoragePaths::instanceDirectory(id)+QStringLiteral("/core.log"));
        if(file.open(QIODevice::ReadOnly|QIODevice::Text)){
            const QByteArray bytes=file.readAll();const QString latest=QString::fromUtf8(bytes.right(2*1024*1024));
            if(logsViewer_->toPlainText()!=latest){logsViewer_->setPlainText(latest);auto cursor=logsViewer_->textCursor();cursor.movePosition(QTextCursor::End);logsViewer_->setTextCursor(cursor);}
        }
    });
    logsTimer->start(2000);

    // Settings uses dedicated sections so appearance, runtime, network and data
    // controls remain discoverable as the application grows.
    auto* settingsPage=new QWidget(workspaceTabs_);
    auto* settingsPageLayout=new QVBoxLayout(settingsPage);settingsPageLayout->setContentsMargins(0,0,0,0);
    auto* settingsScroll=new QScrollArea(settingsPage);settingsScroll->setWidgetResizable(true);settingsScroll->setFrameShape(QFrame::NoFrame);
    auto* settingsContent=new QWidget(settingsScroll);auto* settingsLayout=new QVBoxLayout(settingsContent);
    settingsLayout->setContentsMargins(28,32,28,32);settingsLayout->setSpacing(12);
    auto* settingsTitle=new QLabel(QStringLiteral("Settings"),settingsContent);
    settingsTitle->setStyleSheet(QStringLiteral("font-size:26px;font-weight:700;color:palette(window-text);"));settingsLayout->addWidget(settingsTitle);
    auto* settingsSections=new QTabWidget(settingsContent);settingsSections->setObjectName(QStringLiteral("settingsSections"));
    auto makeSection=[&](const QString& title){
        auto* page=new QWidget(settingsSections);auto* layout=new QVBoxLayout(page);
        layout->setContentsMargins(10,12,10,12);layout->setSpacing(12);settingsSections->addTab(page,title);
        return qMakePair(page,layout);
    };
    auto makeSettingsCard=[&](QWidget* parent,QVBoxLayout* target,const QString& title,const QString& description){
        auto* card=new QFrame(parent);card->setObjectName(QStringLiteral("summaryCard"));
        auto* layout=new QVBoxLayout(card);layout->setContentsMargins(16,14,16,14);layout->setSpacing(8);
        auto* heading=new QLabel(title,card);heading->setStyleSheet(QStringLiteral("font-size:13px;font-weight:700;color:palette(window-text);"));
        auto* detail=new QLabel(description,card);detail->setWordWrap(true);detail->setStyleSheet(QStringLiteral("font-size:10px;color:palette(text);"));
        layout->addWidget(heading);layout->addWidget(detail);target->addWidget(card);return layout;
    };
    auto [appearancePage,appearancePageLayout]=makeSection(QStringLiteral("Appearance"));
    appearancePage->setObjectName(QStringLiteral("appearancePage"));
    appearancePageLayout->setContentsMargins(28,32,28,32);
    auto* appearanceTitle=new QLabel(QStringLiteral("Appearance"),appearancePage);
    appearanceTitle->setStyleSheet(QStringLiteral("font-size:26px;font-weight:700;color:palette(window-text);"));
    auto* appearanceSubtitle=new QLabel(QStringLiteral("Theme, accent, density and typography. Changes apply immediately."),appearancePage);
    appearanceSubtitle->setStyleSheet(QStringLiteral("font-size:13px;color:palette(text);"));
    appearancePageLayout->addWidget(appearanceTitle);
    appearancePageLayout->addWidget(appearanceSubtitle);
    auto* appearanceLayout=makeSettingsCard(appearancePage,appearancePageLayout,QStringLiteral("Theme presets"),QStringLiteral("Choose a neutral palette. Accent color is configured independently."));
    auto* themeChoice=new QComboBox(appearancePage);themeChoice->setObjectName(QStringLiteral("themeChoice"));
    themeChoice->addItem(QStringLiteral("Follow system"),QStringLiteral("system"));
    themeChoice->addItem(QStringLiteral("Graphite"),QStringLiteral("graphite"));
    themeChoice->addItem(QStringLiteral("Midnight Navy"),QStringLiteral("midnight-navy"));
    themeChoice->addItem(QStringLiteral("OLED Black"),QStringLiteral("oled-black"));
    themeChoice->addItem(QStringLiteral("Paper Light"),QStringLiteral("paper-light"));
    themeChoice->addItem(QStringLiteral("Sand Light"),QStringLiteral("sand-light"));
    QSettings appearanceSettings;QString activeTheme=appearanceSettings.value(QStringLiteral("ui/theme"),QStringLiteral("graphite")).toString();
    if(activeTheme==QStringLiteral("dark"))activeTheme=QStringLiteral("graphite");
    if(activeTheme==QStringLiteral("light"))activeTheme=QStringLiteral("paper-light");
    themeChoice->setCurrentIndex(qMax(0,themeChoice->findData(activeTheme)));themeChoice->hide();
    auto* themeCards=new QGridLayout;
    QList<QPushButton*> themeCardButtons;
    const QList<QPair<QString,QString>> themeOptions{
        {QStringLiteral("Follow system"),QStringLiteral("system")},
        {QStringLiteral("Graphite"),QStringLiteral("graphite")},
        {QStringLiteral("Midnight Navy"),QStringLiteral("midnight-navy")},
        {QStringLiteral("OLED Black"),QStringLiteral("oled-black")},
        {QStringLiteral("Paper Light"),QStringLiteral("paper-light")},
        {QStringLiteral("Sand Light"),QStringLiteral("sand-light")}
    };
    for(int i=0;i<themeOptions.size();++i){
        auto* button=new QPushButton(themeOptions.at(i).first,appearancePage);
        button->setCheckable(true);button->setMinimumSize(142,64);
        button->setProperty("themeValue",themeOptions.at(i).second);
        button->setStyleSheet(QStringLiteral(
            "QPushButton{background:palette(alternate-base);border:1px solid palette(mid);border-radius:10px;text-align:left;padding:10px;font-weight:650;}"
            "QPushButton:checked{background:palette(button);border:2px solid palette(highlight);color:palette(link);}"
        ));
        themeCardButtons.append(button);themeCards->addWidget(button,i/3,i%3);
        connect(button,&QPushButton::clicked,this,[themeChoice,button]{themeChoice->setCurrentIndex(themeChoice->findData(button->property("themeValue").toString()));});
    }
    appearanceLayout->addLayout(themeCards);
    auto* tokenCard=makeSettingsCard(appearancePage,appearancePageLayout,QStringLiteral("Theme tokens"),QStringLiteral("Export the active palette or import a saved CoreDeck theme."));
    auto* themeTokensView=new QPlainTextEdit(appearancePage);themeTokensView->setReadOnly(true);
    themeTokensView->setMaximumHeight(150);themeTokensView->setLineWrapMode(QPlainTextEdit::NoWrap);
    themeTokensView->setFont(QFont(QStringLiteral("JetBrains Mono"),9));
    tokenCard->addWidget(themeTokensView);
    const auto refreshThemeTokens=[themeTokensView,themeChoice]{
        const QPalette p=QApplication::palette();
        QJsonObject tokens{
            {QStringLiteral("theme"),themeChoice->currentData().toString()},
            {QStringLiteral("accent"),QSettings().value(QStringLiteral("ui/accent"),QStringLiteral("blue")).toString()},
            {QStringLiteral("bg"),p.color(QPalette::Window).name()},
            {QStringLiteral("side"),p.color(QPalette::Dark).name()},
            {QStringLiteral("surface"),p.color(QPalette::Button).name()},
            {QStringLiteral("surface2"),p.color(QPalette::AlternateBase).name()},
            {QStringLiteral("sunken"),p.color(QPalette::Base).name()},
            {QStringLiteral("borderStrong"),p.color(QPalette::Mid).name()},
            {QStringLiteral("text"),p.color(QPalette::WindowText).name()},
            {QStringLiteral("accentColor"),p.color(QPalette::Highlight).name()},
            {QStringLiteral("accentText"),p.color(QPalette::Link).name()}
        };
        themeTokensView->setPlainText(QString::fromUtf8(QJsonDocument(tokens).toJson(QJsonDocument::Indented)));
    };
    connect(themeChoice,qOverload<int>(&QComboBox::currentIndexChanged),this,[this,themeChoice,themeCardButtons,refreshThemeTokens](int index){
        const QString theme=themeChoice->itemData(index).toString();QSettings settings;
        settings.setValue(QStringLiteral("ui/theme"),theme);
        if(theme==QStringLiteral("paper-light")||theme==QStringLiteral("sand-light"))settings.setValue(QStringLiteral("ui/lightPreset"),theme);
        else if(theme!=QStringLiteral("system"))settings.setValue(QStringLiteral("ui/darkPreset"),theme);
        QApplication::setPalette(coreDeckPalette(theme));refreshJsonHighlighters(this);
        for(auto* card:themeCardButtons)card->setChecked(card->property("themeValue").toString()==theme);
        refreshThemeTokens();
    });
    for(auto* card:themeCardButtons)card->setChecked(card->property("themeValue").toString()==activeTheme);
    appearanceLayout->addWidget(new QLabel(QStringLiteral("Accent color"),appearancePage));
    auto* accentRow=new QHBoxLayout;
    QList<QPushButton*> accentSwatches;
    const QString activeAccent=appearanceSettings.value(QStringLiteral("ui/accent"),QStringLiteral("blue")).toString();
    const QList<QPair<QString,QString>> accentChoices{
        {QStringLiteral("blue"),QStringLiteral("#5B8CFF")},{QStringLiteral("teal"),QStringLiteral("#22B8A6")},
        {QStringLiteral("violet"),QStringLiteral("#9B7BFF")},{QStringLiteral("amber"),QStringLiteral("#F5A524")},
        {QStringLiteral("rose"),QStringLiteral("#F06A8D")}
    };
    for(const auto& choice:accentChoices){
        auto* swatch=new QPushButton(appearancePage);swatch->setFixedSize(44,44);swatch->setToolTip(choice.first);swatch->setCheckable(true);
        swatch->setChecked(choice.first==activeAccent);accentSwatches.append(swatch);
        swatch->setStyleSheet(QStringLiteral("QPushButton{background:%1;border:2px solid palette(mid);border-radius:22px;padding:0;}QPushButton:checked{border:3px solid palette(window-text);}").arg(choice.second));
        connect(swatch,&QPushButton::clicked,this,[this,themeChoice,accent=choice.first,accentSwatches,refreshThemeTokens]{
            QSettings settings;settings.setValue(QStringLiteral("ui/accent"),accent);
            for(auto* other:accentSwatches)other->setChecked(other->toolTip()==accent);
            QApplication::setPalette(coreDeckPalette(themeChoice->currentData().toString()));refreshJsonHighlighters(this);
            refreshThemeTokens();
        });
        accentRow->addWidget(swatch);
    }
    accentRow->addStretch();appearanceLayout->addLayout(accentRow);
    auto* densityChoice=new QComboBox(appearancePage);densityChoice->setObjectName(QStringLiteral("uiDensityChoice"));
    densityChoice->addItem(QStringLiteral("Compact"),QStringLiteral("compact"));
    densityChoice->addItem(QStringLiteral("Comfortable"),QStringLiteral("comfortable"));
    densityChoice->addItem(QStringLiteral("Spacious"),QStringLiteral("spacious"));
    QSettings densitySettings;densityChoice->setCurrentIndex(qMax(0,densityChoice->findData(densitySettings.value(QStringLiteral("ui/density"),QStringLiteral("comfortable")).toString())));
    appearanceLayout->addWidget(new QLabel(QStringLiteral("Density"),appearancePage));appearanceLayout->addWidget(densityChoice);
    auto* uiFontChoice=new QComboBox(appearancePage);uiFontChoice->addItems({QStringLiteral("Inter"),QStringLiteral("System UI"),QStringLiteral("Noto Sans"),QStringLiteral("Vazirmatn")});
    uiFontChoice->setCurrentText(appearanceSettings.value(QStringLiteral("ui/fontFamily"),QStringLiteral("Inter")).toString());
    appearanceLayout->addWidget(new QLabel(QStringLiteral("UI font"),appearancePage));appearanceLayout->addWidget(uiFontChoice);
    auto* codeFontChoice=new QComboBox(appearancePage);codeFontChoice->addItems({QStringLiteral("JetBrains Mono"),QStringLiteral("Cascadia Code"),QStringLiteral("Monospace")});
    codeFontChoice->setCurrentText(appearanceSettings.value(QStringLiteral("ui/codeFont"),QStringLiteral("JetBrains Mono")).toString());
    appearanceLayout->addWidget(new QLabel(QStringLiteral("Code font"),appearancePage));appearanceLayout->addWidget(codeFontChoice);
    auto* fontScaleSlider=new QSlider(Qt::Horizontal,appearancePage);fontScaleSlider->setRange(80,140);fontScaleSlider->setSingleStep(10);fontScaleSlider->setPageStep(10);
    fontScaleSlider->setValue(appearanceSettings.value(QStringLiteral("ui/fontScale"),100).toInt());
    auto* fontScaleLabel=new QLabel(QStringLiteral("%1%").arg(fontScaleSlider->value()),appearancePage);
    appearanceLayout->addWidget(new QLabel(QStringLiteral("UI scale"),appearancePage));
    auto* scaleRow=new QHBoxLayout;scaleRow->addWidget(fontScaleSlider,1);scaleRow->addWidget(fontScaleLabel);appearanceLayout->addLayout(scaleRow);
    auto* radiusSlider=new QSlider(Qt::Horizontal,appearancePage);radiusSlider->setRange(0,20);
    radiusSlider->setValue(appearanceSettings.value(QStringLiteral("ui/cornerRadius"),12).toInt());
    auto* radiusLabel=new QLabel(QString::number(radiusSlider->value())+QStringLiteral(" px"),appearancePage);
    appearanceLayout->addWidget(new QLabel(QStringLiteral("Corner radius"),appearancePage));
    auto* radiusRow=new QHBoxLayout;radiusRow->addWidget(radiusSlider,1);radiusRow->addWidget(radiusLabel);appearanceLayout->addLayout(radiusRow);
    const auto persistAppearance=[densityChoice,uiFontChoice,codeFontChoice,fontScaleSlider,radiusSlider,fontScaleLabel,radiusLabel,applyUiAppearance]{
        QSettings settings;
        settings.setValue(QStringLiteral("ui/density"),densityChoice->currentData().toString());
        settings.setValue(QStringLiteral("ui/fontScale"),fontScaleSlider->value());
        settings.setValue(QStringLiteral("ui/fontFamily"),uiFontChoice->currentText());
        settings.setValue(QStringLiteral("ui/codeFont"),codeFontChoice->currentText());
        settings.setValue(QStringLiteral("ui/cornerRadius"),radiusSlider->value());
        fontScaleLabel->setText(QStringLiteral("%1%").arg(fontScaleSlider->value()));
        radiusLabel->setText(QString::number(radiusSlider->value())+QStringLiteral(" px"));
        applyUiAppearance(densityChoice->currentData().toString(),fontScaleSlider->value(),uiFontChoice->currentText(),codeFontChoice->currentText(),radiusSlider->value());
    };
    connect(densityChoice,qOverload<int>(&QComboBox::currentIndexChanged),this,[persistAppearance](int){persistAppearance();});
    connect(uiFontChoice,qOverload<int>(&QComboBox::currentIndexChanged),this,[persistAppearance](int){persistAppearance();});
    connect(codeFontChoice,qOverload<int>(&QComboBox::currentIndexChanged),this,[persistAppearance](int){persistAppearance();});
    connect(fontScaleSlider,&QSlider::valueChanged,this,[persistAppearance](int){persistAppearance();});
    connect(radiusSlider,&QSlider::valueChanged,this,[persistAppearance](int){persistAppearance();});
    auto* previewCard=new QFrame(appearancePage);previewCard->setObjectName(QStringLiteral("summaryCard"));
    auto* previewLayout=new QVBoxLayout(previewCard);previewLayout->setContentsMargins(14,12,14,12);
    previewLayout->addWidget(new QLabel(QStringLiteral("LIVE PREVIEW  ·  CoreDeck"),previewCard));
    auto* previewButton=new QPushButton(QStringLiteral("Start instance"),previewCard);previewButton->setObjectName(QStringLiteral("primaryButton"));
    previewLayout->addWidget(previewButton);appearancePageLayout->addWidget(previewCard);
    auto* themeExportButton=new QPushButton(QStringLiteral("Export .json"),appearancePage);
    auto* themeImportButton=new QPushButton(QStringLiteral("Import theme…"),appearancePage);
    auto* themeFileRow=new QHBoxLayout;themeFileRow->addWidget(themeExportButton);themeFileRow->addWidget(themeImportButton);themeFileRow->addStretch();
    appearancePageLayout->addLayout(themeFileRow);
    connect(themeExportButton,&QPushButton::clicked,this,[this,themeTokensView]{
        const QString path=QFileDialog::getSaveFileName(this,QStringLiteral("Export theme"),QStringLiteral("coredeck-theme.json"),QStringLiteral("JSON files (*.json)"));
        if(path.isEmpty())return;QSaveFile file(path);const QByteArray bytes=themeTokensView->toPlainText().toUtf8();
        if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())QMessageBox::warning(this,QStringLiteral("Export failed"),file.errorString());
    });
    connect(themeImportButton,&QPushButton::clicked,this,[this,themeChoice,refreshThemeTokens]{
        const QString path=QFileDialog::getOpenFileName(this,QStringLiteral("Import theme"),QString(),QStringLiteral("JSON files (*.json)"));
        if(path.isEmpty())return;QFile file(path);if(!file.open(QIODevice::ReadOnly)){QMessageBox::warning(this,QStringLiteral("Import failed"),file.errorString());return;}
        QJsonParseError error;const auto doc=QJsonDocument::fromJson(file.readAll(),&error);
        if(error.error!=QJsonParseError::NoError||!doc.isObject()){QMessageBox::warning(this,QStringLiteral("Invalid theme"),error.errorString());return;}
        const QJsonObject object=doc.object();const QString theme=object.value(QStringLiteral("theme")).toString(QStringLiteral("graphite"));
        const QString accent=object.value(QStringLiteral("accent")).toString(QStringLiteral("blue"));
        const QStringList validThemes{QStringLiteral("system"),QStringLiteral("graphite"),QStringLiteral("midnight-navy"),QStringLiteral("oled-black"),QStringLiteral("paper-light"),QStringLiteral("sand-light")};
        const QStringList validAccents{QStringLiteral("blue"),QStringLiteral("teal"),QStringLiteral("violet"),QStringLiteral("amber"),QStringLiteral("rose")};
        if(!validThemes.contains(theme)||!validAccents.contains(accent)){QMessageBox::warning(this,QStringLiteral("Invalid theme"),QStringLiteral("Theme or accent value is not supported."));return;}
        QSettings settings;settings.setValue(QStringLiteral("ui/accent"),accent);settings.setValue(QStringLiteral("ui/theme"),theme);
        themeChoice->setCurrentIndex(themeChoice->findData(theme));
        QApplication::setPalette(coreDeckPalette(theme));refreshJsonHighlighters(this);refreshThemeTokens();
    });
    appearancePageLayout->addStretch();

    auto [generalPage,generalPageLayout]=makeSection(QStringLiteral("General"));
    auto* generalLayout=makeSettingsCard(generalPage,generalPageLayout,QStringLiteral("Application Behavior"),QStringLiteral("Instance auto-start is configured individually in Edit Instance. Bulk stop can require confirmation."));
    auto* confirmStopAll=new QCheckBox(QStringLiteral("Ask before stopping all Instances"),generalPage);
    auto* confirmDestructive=new QCheckBox(QStringLiteral("Confirm destructive actions (delete Instance, Profile or Server)"),generalPage);
    QSettings generalSettings;confirmStopAll->setChecked(generalSettings.value(QStringLiteral("general/confirmStopAll"),true).toBool());
    confirmDestructive->setChecked(generalSettings.value(QStringLiteral("general/confirmDestructive"),true).toBool());
    generalLayout->addWidget(confirmStopAll);generalLayout->addWidget(confirmDestructive);
    connect(confirmStopAll,&QCheckBox::toggled,this,[](bool checked){QSettings settings;settings.setValue(QStringLiteral("general/confirmStopAll"),checked);});
    connect(confirmDestructive,&QCheckBox::toggled,this,[](bool checked){QSettings settings;settings.setValue(QStringLiteral("general/confirmDestructive"),checked);});
    generalPageLayout->addStretch();

    auto [networkPage,networkPageLayout]=makeSection(QStringLiteral("Network"));
    auto* dnsSettingsLayout=makeSettingsCard(networkPage,networkPageLayout,QStringLiteral("DNS && Routing"),QStringLiteral("Configure DNS servers, routing rules and outbound policy for the selected Instance."));
    auto* dnsSettingsButton=new QPushButton(QStringLiteral("Open DNS && Routing settings…"),networkPage);
    dnsSettingsButton->setObjectName(QStringLiteral("primaryButton"));dnsSettingsLayout->addWidget(dnsSettingsButton);
    connect(dnsSettingsButton,&QPushButton::clicked,this,[this]{editDnsRouting();});
    networkPageLayout->addStretch();

    auto [coresSettingsSectionPage,coresSettingsSectionLayout]=makeSection(QStringLiteral("Cores"));
    auto* coreSettingsLayout=makeSettingsCard(coresSettingsSectionPage,coresSettingsSectionLayout,QStringLiteral("Proxy Cores"),QStringLiteral("Manage Xray and sing-box versions, executable paths, installation and validation."));
    auto* defaultCoreChoice=new QComboBox(coresSettingsSectionPage);defaultCoreChoice->setObjectName(QStringLiteral("defaultCoreChoice"));
    defaultCoreChoice->addItem(QStringLiteral("Xray"),static_cast<int>(CoreType::Xray));defaultCoreChoice->addItem(QStringLiteral("sing-box"),static_cast<int>(CoreType::SingBox));
    QSettings corePreferences;const int preferredCore=corePreferences.value(QStringLiteral("cores/defaultType"),static_cast<int>(CoreType::Xray)).toInt();
    defaultCoreChoice->setCurrentIndex(qMax(0,defaultCoreChoice->findData(preferredCore)));
    coreSettingsLayout->addWidget(new QLabel(QStringLiteral("Default Core for new Instances"),coresSettingsSectionPage));coreSettingsLayout->addWidget(defaultCoreChoice);
    connect(defaultCoreChoice,qOverload<int>(&QComboBox::currentIndexChanged),this,[defaultCoreChoice](int index){QSettings settings;settings.setValue(QStringLiteral("cores/defaultType"),defaultCoreChoice->itemData(index).toInt());});

    auto* openCoreSettingsButton=new QPushButton(QStringLiteral("Open Core Manager"),coresSettingsSectionPage);
    connect(openCoreSettingsButton,&QPushButton::clicked,this,[this]{workspaceTabs_->setCurrentIndex(4);});
    coreSettingsLayout->addWidget(openCoreSettingsButton);coresSettingsSectionLayout->addStretch();

    auto [storagePage,storagePageLayout]=makeSection(QStringLiteral("Storage"));
    auto* dataSettingsLayout=makeSettingsCard(storagePage,storagePageLayout,QStringLiteral("Application Data"),QStringLiteral("Portable data location, SQLite database, Instance configurations, logs and backup files."));
    auto* dataPath=new QLabel(StoragePaths::dataDirectory(),storagePage);dataPath->setTextInteractionFlags(Qt::TextSelectableByMouse);dataPath->setWordWrap(true);dataPath->setStyleSheet(QStringLiteral("font-size:10px;color:palette(text);"));
    dataSettingsLayout->addWidget(dataPath);
    auto* dataButtons=new QHBoxLayout;auto* backupSettingsButton=new QPushButton(QStringLiteral("Backup Data…"),storagePage);auto* restoreSettingsButton=new QPushButton(QStringLiteral("Restore Backup…"),storagePage);
    dataButtons->addWidget(backupSettingsButton);dataButtons->addWidget(restoreSettingsButton);dataButtons->addStretch();dataSettingsLayout->addLayout(dataButtons);
    connect(backupSettingsButton,&QPushButton::clicked,this,[this]{backupData();});connect(restoreSettingsButton,&QPushButton::clicked,this,[this]{restoreData();});
    storagePageLayout->addStretch();

    auto [updatesPage,updatesPageLayout]=makeSection(QStringLiteral("Updates"));
    auto* updatesLayout=makeSettingsCard(updatesPage,updatesPageLayout,QStringLiteral("CoreDeck Releases"),QStringLiteral("Review published application releases and release notes. Core binaries are managed separately in Core Manager."));
    auto* currentVersion=new QLabel(QStringLiteral("Installed application version: %1").arg(QCoreApplication::applicationVersion().isEmpty()?QStringLiteral("Unknown"):QCoreApplication::applicationVersion()),updatesPage);
    currentVersion->setObjectName(QStringLiteral("installedApplicationVersion"));currentVersion->setTextInteractionFlags(Qt::TextSelectableByMouse);
    updatesLayout->addWidget(currentVersion);
    auto* releaseButtons=new QHBoxLayout;auto* openReleases=new QPushButton(QStringLiteral("Open CoreDeck Releases"),updatesPage);
    auto* manageCoreUpdates=new QPushButton(QStringLiteral("Manage Core Updates"),updatesPage);
    releaseButtons->addWidget(openReleases);releaseButtons->addWidget(manageCoreUpdates);releaseButtons->addStretch();updatesLayout->addLayout(releaseButtons);
    connect(openReleases,&QPushButton::clicked,this,[]{QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/majid1605/CoreDeck/releases")));});
    connect(manageCoreUpdates,&QPushButton::clicked,this,[this]{workspaceTabs_->setCurrentIndex(4);});
    updatesPageLayout->addStretch();

    auto [advancedPage,advancedPageLayout]=makeSection(QStringLiteral("Advanced"));
    auto* advancedJsonLayout=makeSettingsCard(advancedPage,advancedPageLayout,QStringLiteral("JSON Configuration"),QStringLiteral("Inspect or edit the selected Instance's raw Xray JSON and DNS/routing overrides. Unknown JSON fields are preserved by the editor."));
    auto* jsonButtons=new QHBoxLayout;auto* rawJsonButton=new QPushButton(QStringLiteral("Edit Core JSON…"),advancedPage);auto* routingJsonButton=new QPushButton(QStringLiteral("Edit DNS / Routing JSON…"),advancedPage);
    jsonButtons->addWidget(rawJsonButton);jsonButtons->addWidget(routingJsonButton);jsonButtons->addStretch();advancedJsonLayout->addLayout(jsonButtons);
    connect(rawJsonButton,&QPushButton::clicked,this,[this]{editRawConfig();});connect(routingJsonButton,&QPushButton::clicked,this,[this]{editDnsRouting();});
    advancedPageLayout->addStretch();

    settingsLayout->addWidget(settingsSections,1);settingsScroll->setWidget(settingsContent);settingsPageLayout->addWidget(settingsScroll);
    workspaceTabs_->addTab(settingsPage,QStringLiteral("Settings"));

    // Dedicated, working Config Editor workspace. Generated configs are
    // read-only; edits are persisted as validated atomic raw overrides.
    auto* configPage=new QWidget(workspaceTabs_);
    auto* configLayout=new QVBoxLayout(configPage);
    configLayout->setContentsMargins(28,32,28,32);configLayout->setSpacing(14);
    auto* configHeading=new QHBoxLayout;
    auto* configTitle=new QLabel(QStringLiteral("Config Editor"),configPage);
    configTitle->setStyleSheet(QStringLiteral("font-size:26px;font-weight:700;color:palette(window-text);"));
    auto* configDescription=new QLabel(QStringLiteral("Inspect generated core configuration or maintain a validated raw override."),configPage);
    configDescription->setStyleSheet(QStringLiteral("font-size:13px;color:palette(text);"));
    auto* configHeadingText=new QVBoxLayout;configHeadingText->setSpacing(4);
    configHeadingText->addWidget(configTitle);configHeadingText->addWidget(configDescription);
    configHeading->addLayout(configHeadingText);configHeading->addStretch();
    configLayout->addLayout(configHeading);
    auto* configToolbar=new QHBoxLayout;
    configEditorInstanceSelector_=new QComboBox(configPage);
    configEditorInstanceSelector_->setMinimumWidth(220);
    configEditorModeSelector_=new QComboBox(configPage);
    configEditorModeSelector_->addItem(QStringLiteral("Generated from form · read-only"),QStringLiteral("generated"));
    configEditorModeSelector_->addItem(QStringLiteral("Raw override · editable"),QStringLiteral("raw"));
    configToolbar->addWidget(new QLabel(QStringLiteral("Instance"),configPage));
    configToolbar->addWidget(configEditorInstanceSelector_);
    configToolbar->addSpacing(12);
    configToolbar->addWidget(configEditorModeSelector_);
    configToolbar->addStretch();
    auto* formatConfigButton=new QPushButton(QStringLiteral("Format"),configPage);
    auto* copyConfigButton=new QPushButton(QStringLiteral("Copy"),configPage);
    auto* exportConfigButton=new QPushButton(QStringLiteral("Export .json"),configPage);
    auto* saveConfigOnlyButton=new QPushButton(QStringLiteral("Save"),configPage);
    auto* saveConfigButton=new QPushButton(QStringLiteral("Save & restart instance"),configPage);
    saveConfigButton->setObjectName(QStringLiteral("primaryButton"));
    configToolbar->addWidget(formatConfigButton);configToolbar->addWidget(copyConfigButton);
    configToolbar->addWidget(exportConfigButton);configToolbar->addWidget(saveConfigOnlyButton);configToolbar->addWidget(saveConfigButton);
    configLayout->addLayout(configToolbar);
    auto* configBody=new QHBoxLayout;configBody->setSpacing(12);
    configEditorText_=new QPlainTextEdit(configPage);
    configEditorText_->setObjectName(QStringLiteral("configEditorText"));
    configEditorText_->setLineWrapMode(QPlainTextEdit::NoWrap);
    configEditorText_->setTabStopDistance(32);
    configEditorText_->setFont(QFont(QStringLiteral("JetBrains Mono"),10));
    new JsonSyntaxHighlighter(configEditorText_->document());
    configBody->addWidget(configEditorText_,1);
    auto* validationCard=new QFrame(configPage);validationCard->setObjectName(QStringLiteral("summaryCard"));
    validationCard->setMinimumWidth(230);validationCard->setMaximumWidth(280);
    auto* validationLayout=new QVBoxLayout(validationCard);
    validationLayout->setContentsMargins(14,14,14,14);validationLayout->setSpacing(10);
    auto* validationTitle=new QLabel(QStringLiteral("VALIDATION"),validationCard);
    validationTitle->setStyleSheet(QStringLiteral("font-size:11px;font-weight:700;color:palette(text);"));
    configEditorStatus_=new QLabel(QStringLiteral("Select an Instance to inspect its configuration."),validationCard);
    configEditorStatus_->setWordWrap(true);
    validationLayout->addWidget(validationTitle);validationLayout->addWidget(configEditorStatus_);
    auto* discardOverrideButton=new QPushButton(QStringLiteral("Discard override"),validationCard);
    validationLayout->addStretch();validationLayout->addWidget(discardOverrideButton);
    configBody->addWidget(validationCard);
    configLayout->addLayout(configBody,1);
    workspaceTabs_->addTab(configPage,QStringLiteral("Config Editor"));
    settingsSections->removeTab(settingsSections->indexOf(appearancePage));
    appearancePage->setParent(workspaceTabs_);
    workspaceTabs_->addTab(appearancePage,QStringLiteral("Appearance"));
    connect(configEditorInstanceSelector_,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int){refreshConfigEditor();});
    connect(configEditorModeSelector_,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int){
        if(configEditorModeSelector_&&configEditorModeSelector_->currentData().toString()==QStringLiteral("raw")){
            if(QMessageBox::question(this,QStringLiteral("Reveal raw configuration"),
                QStringLiteral("Raw configuration may contain passwords, UUIDs and private keys. Reveal these secrets in the editor?"))!=QMessageBox::Yes){
                const QSignalBlocker blocker(configEditorModeSelector_);configEditorModeSelector_->setCurrentIndex(0);
            }
        }
        refreshConfigEditor();
    });
    connect(formatConfigButton,&QPushButton::clicked,this,[this]{
        if(!configEditorText_)return;
        QJsonParseError error;const auto doc=QJsonDocument::fromJson(configEditorText_->toPlainText().toUtf8(),&error);
        if(error.error!=QJsonParseError::NoError||!doc.isObject()){
            if(configEditorStatus_)configEditorStatus_->setText(QStringLiteral("Invalid JSON: %1").arg(error.errorString()));
            return;
        }
        configEditorText_->setPlainText(QString::fromUtf8(doc.toJson(QJsonDocument::Indented)));
        refreshConfigEditor();
    });
    connect(copyConfigButton,&QPushButton::clicked,this,[this]{if(configEditorText_)QApplication::clipboard()->setText(configEditorText_->toPlainText());});
    connect(exportConfigButton,&QPushButton::clicked,this,[this]{exportConfigEditor();});
    connect(saveConfigOnlyButton,&QPushButton::clicked,this,[this]{saveConfigEditor(false);});
    connect(saveConfigButton,&QPushButton::clicked,this,[this]{saveConfigEditor(true);});
    connect(discardOverrideButton,&QPushButton::clicked,this,[this]{
        if(!configEditorInstanceSelector_)return;
        const QUuid id(configEditorInstanceSelector_->currentData().toString());if(id.isNull())return;
        const QString path=StoragePaths::instanceDirectory(id)+QStringLiteral("/config.override.json");
        if(QFile::exists(path)&&QMessageBox::question(this,QStringLiteral("Discard raw override"),QStringLiteral("Remove this Instance's raw override and return to generated configuration?"))==QMessageBox::Yes){
            if(!QFile::remove(path)){QMessageBox::warning(this,QStringLiteral("Discard failed"),QStringLiteral("Could not remove the override file."));return;}
            if(configEditorModeSelector_)configEditorModeSelector_->setCurrentIndex(0);
            refreshConfigEditor();
        }
    });

    applyUiAppearance(QSettings().value(QStringLiteral("ui/density"),QStringLiteral("comfortable")).toString(),
        QSettings().value(QStringLiteral("ui/fontScale"),100).toInt(),
        QSettings().value(QStringLiteral("ui/fontFamily"),QStringLiteral("Inter")).toString(),
        QSettings().value(QStringLiteral("ui/codeFont"),QStringLiteral("JetBrains Mono")).toString(),
        QSettings().value(QStringLiteral("ui/cornerRadius"),12).toInt());
    refreshThemeTokens();
    addDailyTraffic(0,0);
    refreshInstances();
    loadProfiles();
}
void MainWindow::refreshInstances(){
    invalidateSelectedProfileServersCache();
    const QUuid selected=instanceTable_->currentRow()>=0?QUuid(instanceTable_->item(instanceTable_->currentRow(),0)->data(Qt::UserRole).toString()):QUuid();
    const auto list=registry_.all();const auto profiles=profileRepository_?profileRepository_->profiles():QList<Profile>{};
    QHash<QString,QString> profileNames;int serverCount=0;for(const auto& profile:profiles){profileNames.insert(profile.id.toString(QUuid::WithoutBraces),profile.name);if(profileRepository_)serverCount+=profileRepository_->servers(profile.id).size();}
    int runningCount=0;instanceTable_->setRowCount(static_cast<int>(list.size()));int selectedRow=-1;
    for(qsizetype i=0;i<list.size();++i){const auto& x=list.at(i);const int r=static_cast<int>(i);if(x.state==InstanceState::Running)++runningCount;
        QString serverLabel=QStringLiteral("Not selected");if(!x.chainServerIds.isEmpty())serverLabel=QStringLiteral("Chain · %1 hops").arg(x.chainServerIds.size());else if(profileRepository_&&!x.serverId.isNull()){const auto nodes=profileRepository_->servers(x.profileId);const auto it=std::find_if(nodes.cbegin(),nodes.cend(),[&](const Server& server){return server.id==x.serverId;});if(it!=nodes.cend())serverLabel=it->name+QStringLiteral(" · ")+it->protocol;}
        instanceTable_->setItem(r,0,new QTableWidgetItem(x.name));instanceTable_->setItem(r,1,new QTableWidgetItem(coreTypeName(x.coreType)));instanceTable_->setItem(r,2,new QTableWidgetItem(profileNames.value(x.profileId.toString(QUuid::WithoutBraces),QStringLiteral("—"))));instanceTable_->setItem(r,3,new QTableWidgetItem(serverLabel));instanceTable_->setItem(r,4,new QTableWidgetItem(QString::number(x.socksPort)));instanceTable_->setItem(r,5,new QTableWidgetItem(QString::number(x.httpPort)));instanceTable_->setItem(r,6,new QTableWidgetItem(instanceStateName(x.state)));instanceTable_->setItem(r,7,new QTableWidgetItem(x.autoStart?QStringLiteral("Yes"):QStringLiteral("No")));const auto traffic=trafficCounters_.value(x.id);instanceTable_->setItem(r,8,new QTableWidgetItem(QString::number(traffic.first)));instanceTable_->setItem(r,9,new QTableWidgetItem(QString::number(traffic.second)));instanceTable_->item(r,0)->setData(Qt::UserRole,x.id.toString(QUuid::WithoutBraces));if(x.id==selected)selectedRow=r;
    }
    applyTableFilter(instanceTable_,instanceSearch_?instanceSearch_->text():QString());
    if(selectedRow>=0&&!instanceTable_->isRowHidden(selectedRow))instanceTable_->setCurrentCell(selectedRow,0);
    else{instanceTable_->clearSelection();instanceTable_->setCurrentCell(-1,0);}
    if(instanceListWidget_){
        const QString query=instanceSearch_?instanceSearch_->text().trimmed():QString();
        instanceListWidget_->clear();
        for(const auto& instance:list){
            QString outbound=QStringLiteral("No server selected");
            if(!instance.chainServerIds.isEmpty())outbound=QStringLiteral("Chain · %1 hops").arg(instance.chainServerIds.size());
            else if(profileRepository_&&!instance.serverId.isNull()){
                const auto nodes=profileRepository_->servers(instance.profileId);
                const auto found=std::find_if(nodes.cbegin(),nodes.cend(),[&](const Server& server){return server.id==instance.serverId;});
                if(found!=nodes.cend())outbound=found->name+QStringLiteral(" · ")+found->protocol.toUpper();
            }
            const QString profileName=profileNames.value(instance.profileId.toString(QUuid::WithoutBraces),QStringLiteral("No Profile"));
            const QString searchable=instance.name+QLatin1Char(' ')+coreTypeName(instance.coreType)+QLatin1Char(' ')+profileName+QLatin1Char(' ')+outbound+QLatin1Char(' ')+QString::number(instance.socksPort);
            if(!searchable.contains(query,Qt::CaseInsensitive))continue;
            auto* item=new QListWidgetItem(instanceListWidget_);
            item->setData(Qt::UserRole,instance.id.toString(QUuid::WithoutBraces));item->setSizeHint(QSize(300,66));
            auto* rowWidget=new QWidget(instanceListWidget_);
            auto* rowLayout=new QHBoxLayout(rowWidget);rowLayout->setContentsMargins(10,8,10,8);rowLayout->setSpacing(10);
            auto* dot=new QLabel(instance.state==InstanceState::Running?QStringLiteral("●"):QStringLiteral("○"),rowWidget);
            dot->setStyleSheet(instance.state==InstanceState::Running?QStringLiteral("color:#3FCF8E;font-size:14px;"):QStringLiteral("color:palette(text);font-size:14px;"));
            auto* textLayout=new QVBoxLayout;textLayout->setSpacing(3);
            auto* name=new QLabel(instance.name,rowWidget);name->setStyleSheet(QStringLiteral("font-size:13px;font-weight:700;color:palette(window-text);"));
            auto* details=new QLabel(coreTypeName(instance.coreType)+QStringLiteral(" · ")+outbound,rowWidget);details->setStyleSheet(QStringLiteral("font-size:10px;color:palette(text);"));
            auto* port=new QLabel(QStringLiteral(":%1").arg(instance.socksPort),rowWidget);port->setStyleSheet(QStringLiteral("font-family:'JetBrains Mono',monospace;font-size:11px;color:palette(link);"));
            textLayout->addWidget(name);textLayout->addWidget(details);
            rowLayout->addWidget(dot);rowLayout->addLayout(textLayout,1);rowLayout->addWidget(port);
            rowWidget->setStyleSheet(QStringLiteral("background:transparent;"));
            rowWidget->setAttribute(Qt::WA_TransparentForMouseEvents);
            for(auto* label:rowWidget->findChildren<QLabel*>())label->setAttribute(Qt::WA_TransparentForMouseEvents);
            instanceListWidget_->setItemWidget(item,rowWidget);
            if(instance.id==selected)instanceListWidget_->setCurrentItem(item);
        }
        if(!instanceListWidget_->currentItem()&&instanceListWidget_->count()>0)instanceListWidget_->setCurrentRow(0);
    }
    refreshInstanceDetails();
    if(auto* caption=findChild<QLabel*>(QStringLiteral("sidebarRunningCaption")))caption->setText(QStringLiteral("%1 / %2 instances running").arg(runningCount).arg(list.size()));
    if(instancesSummaryLabel_)instancesSummaryLabel_->setText(QString::number(list.size()));if(runningSummaryLabel_)runningSummaryLabel_->setText(QString::number(runningCount));if(profilesSummaryLabel_)profilesSummaryLabel_->setText(QString::number(serverCount));if(serversSummaryLabel_)serversSummaryLabel_->setText(formatTrafficBytes(dailyTrafficTotals_.first+dailyTrafficTotals_.second));
    if(dashboardRecentEvents_){
        QFile eventFile(StoragePaths::dataDirectory()+QStringLiteral("/coredeck.log"));
        if(eventFile.open(QIODevice::ReadOnly|QIODevice::Text)){
            QByteArray eventBytes=eventFile.readAll();if(eventBytes.size()>16*1024)eventBytes=eventBytes.right(16*1024);
            QStringList eventLines=QString::fromUtf8(eventBytes).split(QLatin1Char('\n'),Qt::SkipEmptyParts);
            if(eventLines.size()>5)eventLines=eventLines.mid(eventLines.size()-5);
            dashboardRecentEvents_->setPlainText(eventLines.join(QLatin1Char('\n')));
        }else dashboardRecentEvents_->setPlainText(QStringLiteral("No CoreDeck events have been recorded yet."));
    }
    if(configEditorInstanceSelector_){
        const QString previous=configEditorInstanceSelector_->currentData().toString();
        const QSignalBlocker blocker(configEditorInstanceSelector_);
        configEditorInstanceSelector_->clear();
        for(const auto& instance:list)configEditorInstanceSelector_->addItem(instance.name,instance.id.toString(QUuid::WithoutBraces));
        int selectedIndex=configEditorInstanceSelector_->findData(previous);
        if(selectedIndex<0&&configEditorInstanceSelector_->count()>0)selectedIndex=0;
        configEditorInstanceSelector_->setCurrentIndex(selectedIndex);
        refreshConfigEditor();
    }
    if(auto* submenu=findChild<QListWidget*>(QStringLiteral("instancesSidebarSubmenu"))){
        submenu->clear();
        for(const auto& instance:list){auto* item=new QListWidgetItem(instance.name+QStringLiteral("  ·  ")+instanceStateName(instance.state),submenu);item->setData(Qt::UserRole,instance.id.toString(QUuid::WithoutBraces));}
    }
    if(auto* submenu=findChild<QListWidget*>(QStringLiteral("profilesSidebarSubmenu"))){
        submenu->clear();
        for(const auto& profile:profiles){auto* item=new QListWidgetItem(profile.name,submenu);item->setData(Qt::UserRole,profile.id.toString(QUuid::WithoutBraces));}
    }

    if(workspaceTabs_){
        for(int tab=0;tab<workspaceTabs_->count();++tab){
            QWidget* page=workspaceTabs_->widget(tab);if(!page)continue;
            const QUuid profileId(page->property("profileId").toString());if(profileId.isNull())continue;
            auto* assignedCard=page->findChild<QPushButton*>(QStringLiteral("profileAssignedInstanceCard"));if(!assignedCard)continue;
            QList<Instance> assigned;
            for(const auto& instance:list)if(instance.profileId==profileId)assigned.append(instance);
            if(assigned.isEmpty()){
                assignedCard->setProperty("instanceId",QString());
                assignedCard->setText(QStringLiteral("NO INSTANCE ASSIGNED  ·  Click to create an Instance for this Profile"));
            }else{
                const Instance& instance=assigned.first();
                assignedCard->setProperty("instanceId",instance.id.toString(QUuid::WithoutBraces));
                QString outbound=QStringLiteral("No server selected");
                if(!instance.chainServerIds.isEmpty())outbound=QStringLiteral("Chain · %1 hops").arg(instance.chainServerIds.size());
                else if(!instance.serverId.isNull()&&profileRepository_){
                    const auto nodes=profileRepository_->servers(profileId);
                    const auto server=std::find_if(nodes.cbegin(),nodes.cend(),[&](const Server& item){return item.id==instance.serverId;});
                    if(server!=nodes.cend())outbound=server->name+QStringLiteral(" · ")+server->protocol.toUpper();
                }
                QString summary=QStringLiteral("INSTANCE  ·  %1     |     %2  ·  %3")
                    .arg(instance.name,coreTypeName(instance.coreType),instanceStateName(instance.state));
                if(assigned.size()>1)summary+=QStringLiteral("     |     WARNING: %1 additional Instances share this Profile").arg(assigned.size()-1);
                assignedCard->setText(summary);
                assignedCard->setToolTip(QStringLiteral("Profile: %1\nOutbound: %2\nSOCKS: %3  ·  HTTP: %4").arg(profileNames.value(profileId.toString(QUuid::WithoutBraces)),outbound).arg(instance.socksPort).arg(instance.httpPort));
            }
        }
    }
    if(dashboardInstancesGrid_){
        instanceTrafficTotalsLabels_.clear();instanceTrafficRateLabels_.clear();
        while(QLayoutItem* item=dashboardInstancesGrid_->takeAt(0)){
            if(QWidget* widget=item->widget())widget->deleteLater();
            delete item;
        }
        const auto instances=registry_.all();
        const int columns=dashboard::columnsForWidth(dashboardInstancesScroll_->viewport()->width());
        for(qsizetype index=0;index<instances.size();++index){
            const Instance instance=instances.at(index);
            const QString profileName=profileNames.value(instance.profileId.toString(QUuid::WithoutBraces),QStringLiteral("No Profile assigned"));
            QString serverName=QStringLiteral("No server selected");
            if(!instance.chainServerIds.isEmpty()){
                serverName=QStringLiteral("Proxy Chain · %1 hops").arg(instance.chainServerIds.size());
            }else if(profileRepository_&&!instance.serverId.isNull()){
                const auto nodes=profileRepository_->servers(instance.profileId);
                const auto server=std::find_if(nodes.cbegin(),nodes.cend(),[&](const Server& value){return value.id==instance.serverId;});
                if(server!=nodes.cend())serverName=server->name+QStringLiteral(" · ")+server->protocol.toUpper();
                else serverName=QStringLiteral("Selected server is unavailable");
            }
            const auto totals=trafficCounters_.value(instance.id);
            const auto rates=trafficRates_.value(instance.id);
            auto* card=new QPushButton(dashboardInstancesScroll_);
            card->setObjectName(QStringLiteral("dashboardInstanceCard"));
            card->setProperty("instanceId",instance.id.toString(QUuid::WithoutBraces));
            card->setCursor(Qt::PointingHandCursor);
            card->setFlat(true);
            card->setFixedSize(dashboard::cardWidthForViewport(dashboardInstancesScroll_->viewport()->width(),columns),dashboard::cardHeight);
            card->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
            card->setContextMenuPolicy(Qt::CustomContextMenu);
            card->setStyleSheet(QStringLiteral(
                "QPushButton#dashboardInstanceCard{background-color:palette(alternate-base);color:palette(button-text);border:1px solid palette(mid);border-radius:10px;text-align:left;padding:0;}"
                "QPushButton#dashboardInstanceCard:hover{background-color:palette(button);border:1px solid palette(highlight);}"
                "QPushButton#dashboardInstanceCard:focus{border:1px solid palette(highlight);}"
            ));
            auto* cardLayout=new QVBoxLayout(card);
            cardLayout->setContentsMargins(16,14,16,14);
            cardLayout->setSpacing(8);
            auto* titleRow=new QHBoxLayout;
            auto* name=new QLabel(instance.name,card);
            name->setStyleSheet(QStringLiteral("font-size:14px;font-weight:700;color:palette(window-text);background:transparent;"));
            auto* state=new QLabel(instanceStateName(instance.state).toUpper(),card);
            const bool darkTheme=QApplication::palette().color(QPalette::Window).lightness()<128;const QString stateColor=instance.state==InstanceState::Running?(darkTheme?QStringLiteral("#65d18a"):QStringLiteral("#21834b")):(instance.state==InstanceState::Failed?(darkTheme?QStringLiteral("#ef8994"):QStringLiteral("#b33442")):((instance.state==InstanceState::Starting||instance.state==InstanceState::Stopping)?(darkTheme?QStringLiteral("#e1bd69"):QStringLiteral("#95640f")):QStringLiteral("palette(text)")));
            state->setStyleSheet(QStringLiteral("font-size:9px;font-weight:700;color:%1;background:transparent;").arg(stateColor));
            titleRow->addWidget(name);titleRow->addStretch();titleRow->addWidget(state);cardLayout->addLayout(titleRow);
            auto* profileLabel=new QLabel(QStringLiteral("PROFILE  ·  %1").arg(profileName),card);
            profileLabel->setStyleSheet(QStringLiteral("font-size:10px;color:palette(text);background:transparent;"));
            auto* serverLabel=new QLabel(QStringLiteral("OUTBOUND  ·  %1").arg(serverName),card);
            serverLabel->setStyleSheet(QStringLiteral("font-size:10px;color:palette(window-text);background:transparent;"));
            serverLabel->setWordWrap(true);
            cardLayout->addWidget(profileLabel);cardLayout->addWidget(serverLabel);
            auto* metrics=new QHBoxLayout;
            auto addMetric=[&](const QString& heading,const QString& value){
                auto* metric=new QVBoxLayout;auto* valueLabel=new QLabel(value,card);
                if(heading==QStringLiteral("UP / DOWN"))instanceTrafficTotalsLabels_.insert(instance.id,valueLabel);
                valueLabel->setStyleSheet(QStringLiteral("font-size:11px;font-weight:700;color:palette(window-text);background:transparent;"));
                auto* caption=new QLabel(heading,card);caption->setStyleSheet(QStringLiteral("font-size:8px;color:palette(text);background:transparent;"));
                metric->addWidget(valueLabel);metric->addWidget(caption);metrics->addLayout(metric);
            };
            addMetric(QStringLiteral("CORE"),coreTypeName(instance.coreType));
            addMetric(QStringLiteral("SOCKS / HTTP"),QStringLiteral("%1 / %2").arg(instance.socksPort).arg(instance.httpPort));
            const bool hasTrafficStats=instance.coreType==CoreType::Xray||instance.coreType==CoreType::SingBox;
            addMetric(QStringLiteral("UP / DOWN"),hasTrafficStats?QStringLiteral("%1 / %2").arg(formatTrafficBytes(totals.first),formatTrafficBytes(totals.second)):QStringLiteral("N/A"));
            cardLayout->addLayout(metrics);
            auto* rateLabel=new QLabel(hasTrafficStats?QStringLiteral("↑ %1/s     ↓ %2/s").arg(formatTrafficBytes(rates.first),formatTrafficBytes(rates.second)):QStringLiteral("N/A"),card);
            instanceTrafficRateLabels_.insert(instance.id,rateLabel);
            rateLabel->setStyleSheet(QStringLiteral("font-size:9px;color:palette(text);background:transparent;"));
            cardLayout->addWidget(rateLabel);
            auto* cardActions=new QHBoxLayout;
            cardActions->setSpacing(5);
            auto makeCardAction=[&](const QString& text,const QString& objectName){
                auto* action=new QPushButton(text,card);
                action->setObjectName(objectName);
                action->setFixedHeight(32);
                action->setMinimumWidth(64);
                action->setMaximumWidth(104);
                action->setFocusPolicy(Qt::NoFocus);
                action->setStyleSheet(QStringLiteral("QPushButton{font-size:9px;padding:2px 6px;border:1px solid palette(mid);border-radius:4px;background:palette(button);color:palette(button-text);}QPushButton:disabled{color:palette(mid);background:palette(alternate-base);border-color:palette(alternate-base);}QPushButton:hover:enabled{border-color:palette(highlight);background:palette(alternate-base);}"));
                cardActions->addWidget(action);
                return action;
            };
            auto* startCardAction=makeCardAction(QStringLiteral("Start"),QStringLiteral("dashboardCardStart"));
            auto* stopCardAction=makeCardAction(QStringLiteral("Stop"),QStringLiteral("dashboardCardStop"));
            auto* restartCardAction=makeCardAction(QStringLiteral("Restart"),QStringLiteral("dashboardCardRestart"));
            startCardAction->setEnabled(instanceActions::canStart(instance.state));
            stopCardAction->setEnabled(instanceActions::canStop(instance.state));
            restartCardAction->setEnabled(instanceActions::canRestart(instance.state));
            cardActions->addStretch();
            cardLayout->addLayout(cardActions);
            cardLayout->addStretch();
            auto selectInstanceInManager=[this,id=instance.id]{
                if(instanceSearch_&&!instanceSearch_->text().isEmpty())instanceSearch_->clear();
                for(int row=0;row<instanceTable_->rowCount();++row){
                    if(instanceTable_->item(row,0)&&QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString())==id){
                        workspaceTabs_->setCurrentIndex(1);
                        instanceTable_->setCurrentCell(row,0);
                        instanceTable_->selectRow(row);
                        if(instanceListWidget_)for(int itemIndex=0;itemIndex<instanceListWidget_->count();++itemIndex)
                            if(instanceListWidget_->item(itemIndex)->data(Qt::UserRole).toString()==id.toString(QUuid::WithoutBraces))instanceListWidget_->setCurrentRow(itemIndex);
                        refreshInstanceDetails();
                        return true;
                    }
                }
                return false;
            };
            connect(card,&QPushButton::clicked,this,[selectInstanceInManager]{
                selectInstanceInManager();
            });
            connect(startCardAction,&QPushButton::clicked,this,[this,selectInstanceInManager]{
                if(selectInstanceInManager())startSelectedInstance();
            });
            connect(stopCardAction,&QPushButton::clicked,this,[this,selectInstanceInManager]{
                if(selectInstanceInManager())stopSelectedInstance();
            });
            connect(restartCardAction,&QPushButton::clicked,this,[this,selectInstanceInManager]{
                if(selectInstanceInManager())restartSelectedInstance();
            });
            for(auto* label:card->findChildren<QLabel*>())label->setAttribute(Qt::WA_TransparentForMouseEvents);
            connect(card,&QWidget::customContextMenuRequested,this,[this,card,id=instance.id](const QPoint& point){
                auto selectInstance=[this,id]{
                    if(instanceSearch_&&!instanceSearch_->text().isEmpty())instanceSearch_->clear();
                    for(int row=0;row<instanceTable_->rowCount();++row){
                        if(instanceTable_->item(row,0)&&QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString())==id){
                            instanceTable_->setCurrentCell(row,0);instanceTable_->selectRow(row);return true;
                        }
                    }
                    return false;
                };
                QMenu menu(this);
                const Instance* current=registry_.find(id);
                if(!current)return;
                const auto actions=ui::addInstanceContextActions(menu,*current);
                auto* start=actions.start;auto* stop=actions.stop;auto* restart=actions.restart;auto* edit=actions.edit;
                auto* duplicate=actions.duplicate;auto* logs=actions.logs;auto* dns=actions.dnsRouting;auto* autoStart=actions.autoStart;auto* remove=actions.remove;
                const auto* chosen=menu.exec(card->mapToGlobal(point));
                if(!chosen||!selectInstance())return;
                if(chosen==start)startSelectedInstance();
                else if(chosen==stop)stopSelectedInstance();
                else if(chosen==restart)restartSelectedInstance();
                else if(chosen==edit)editSelectedInstance();
                else if(chosen==duplicate)duplicateSelectedInstance();
                else if(chosen==logs)viewSelectedInstanceLogs();
                else if(chosen==dns)editDnsRouting();
                else if(chosen==autoStart)toggleAutoStart();
                else if(chosen==remove)removeSelectedInstance();
            });
            dashboardInstancesGrid_->addWidget(card,dashboard::rowForIndex(static_cast<int>(index),columns),dashboard::columnForIndex(static_cast<int>(index),columns),1,1,Qt::AlignHCenter);
            dashboardInstancesGrid_->setColumnStretch(static_cast<int>(index%columns),1);
        }
        if(instances.isEmpty()){
            auto* empty=new QFrame(dashboardInstancesScroll_);
            empty->setObjectName(QStringLiteral("dashboardInstancesEmpty"));
            empty->setMinimumHeight(dashboard::cardHeight);
            empty->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
            empty->setStyleSheet(QStringLiteral("QFrame#dashboardInstancesEmpty{color:palette(text);background:palette(alternate-base);border:1px dashed palette(mid);border-radius:8px;}"));
            auto* emptyLayout=new QVBoxLayout(empty);
            emptyLayout->setContentsMargins(18,16,18,16);
            emptyLayout->setSpacing(8);
            auto* emptyTitle=new QLabel(QStringLiteral("No Instances yet"),empty);
            emptyTitle->setAlignment(Qt::AlignCenter);
            emptyTitle->setStyleSheet(QStringLiteral("font-size:15px;font-weight:700;color:palette(window-text);background:transparent;border:0;"));
            auto* emptyHint=new QLabel(QStringLiteral("Create your first independent proxy runtime to get started."),empty);
            emptyHint->setAlignment(Qt::AlignCenter);
            emptyHint->setStyleSheet(QStringLiteral("font-size:10px;color:palette(text);background:transparent;border:0;"));
            auto* createFirst=new QPushButton(QStringLiteral("+ Create Instance"),empty);
            createFirst->setObjectName(QStringLiteral("dashboardCreateFirstInstance"));
            createFirst->setMaximumWidth(190);
            createFirst->setStyleSheet(QStringLiteral("QPushButton{padding:7px 14px;border:1px solid palette(highlight);border-radius:6px;background:palette(button);color:palette(button-text);}QPushButton:hover{background:palette(highlight);color:palette(highlighted-text);}"));
            auto* actionRow=new QHBoxLayout;actionRow->addStretch();actionRow->addWidget(createFirst);actionRow->addStretch();
            emptyLayout->addStretch();emptyLayout->addWidget(emptyTitle);emptyLayout->addWidget(emptyHint);emptyLayout->addLayout(actionRow);emptyLayout->addStretch();
            connect(createFirst,&QPushButton::clicked,this,[this]{addInstance();});
            dashboardInstancesGrid_->addWidget(empty,0,0,1,columns);
        }
    }
    if(activeInstanceSelector_){
        const QString selectedId=selected.isNull()?QString():selected.toString(QUuid::WithoutBraces);
        const QSignalBlocker blocker(activeInstanceSelector_);
        activeInstanceSelector_->clear();
        for(const auto& item:list)activeInstanceSelector_->addItem(item.name+QStringLiteral(" (")+coreTypeName(item.coreType)+QStringLiteral(")"),item.id.toString(QUuid::WithoutBraces));
        const int index=activeInstanceSelector_->findData(selectedId);
        activeInstanceSelector_->setCurrentIndex(index);
    }
    const Instance* active=selected.isNull()?nullptr:registry_.find(selected);
    if(focusedInstanceHeader_)focusedInstanceHeader_->setText(active?QStringLiteral("●  Focused: %1  ·  %2  ·  SOCKS:%3").arg(active->name,coreTypeName(active->coreType)).arg(active->socksPort):QStringLiteral("●  Focused: —"));
    if(auto* label=findChild<QLabel*>(QStringLiteral("statusRunning")))label->setText(QStringLiteral("%1/%2 Instances Running").arg(runningCount).arg(list.size()));
    if(activeInstanceMeta_)activeInstanceMeta_->setText(active?QStringLiteral("SOCKS:%1   HTTP:%2").arg(active->socksPort).arg(active->httpPort):QStringLiteral("SOCKS: —     HTTP: —"));
    if(activeInstanceStatus_){
        activeInstanceStatus_->setText(active?instanceStateName(active->state).toUpper():QStringLiteral("NO INSTANCE"));
        const bool darkStatusTheme=QApplication::palette().color(QPalette::Window).lightness()<128;const QString statusColor=active&&active->state==InstanceState::Running?(darkStatusTheme?QStringLiteral("#65d18a"):QStringLiteral("#21834b")):(active&&active->state==InstanceState::Starting?(darkStatusTheme?QStringLiteral("#e1bd69"):QStringLiteral("#95640f")):QStringLiteral("palette(text)"));
        activeInstanceStatus_->setStyleSheet(QStringLiteral("font-size:9px;font-weight:700;color:%1;").arg(statusColor));
    }
    if(auto* label=findChild<QLabel*>(QStringLiteral("activeOutboundValue"))){
        QString outbound=QStringLiteral("No server selected");
        if(active){
            if(!active->chainServerIds.isEmpty())outbound=QStringLiteral("Proxy Chain · %1 hops").arg(active->chainServerIds.size());
            else if(profileRepository_&&!active->serverId.isNull()){
                const auto nodes=profileRepository_->servers(active->profileId);
                const auto it=std::find_if(nodes.cbegin(),nodes.cend(),[&](const Server& server){return server.id==active->serverId;});
                if(it!=nodes.cend()){outbound=it->name+QStringLiteral(" · ")+it->protocol;const QString latency=latencyResults_.value(it->id);if(!latency.isEmpty())outbound+=QStringLiteral(" · ")+latency;}
            }
        }
        label->setText(outbound);
    }
    if(auto* label=findChild<QLabel*>(QStringLiteral("activeProcessValue")))
        label->setText(active?instanceStateName(active->state):QStringLiteral("No active Instance"));
    if(auto* label=findChild<QLabel*>(QStringLiteral("activeTrafficValue"))){
        const auto totals=active?trafficCounters_.value(active->id):QPair<quint64,quint64>{0,0};
        const bool hasStats=active&&(active->coreType==CoreType::Xray||active->coreType==CoreType::SingBox);
        label->setText(!active?QStringLiteral("No active Instance"):(hasStats?QStringLiteral("↑ %1 B     ↓ %2 B").arg(totals.first).arg(totals.second):QStringLiteral("Traffic statistics unavailable for this core")));
    }
    if(profilesOverviewTable_){
        const QString selectedProfileId=profilesOverviewTable_->currentRow()>=0&&profilesOverviewTable_->item(profilesOverviewTable_->currentRow(),0)
            ?profilesOverviewTable_->item(profilesOverviewTable_->currentRow(),0)->data(Qt::UserRole).toString():QString();
        profilesOverviewTable_->setRowCount(profiles.size());int selectedProfileRow=-1;
        for(int row=0;row<profiles.size();++row){
            const auto& profile=profiles.at(row);const auto nodes=profileRepository_?profileRepository_->servers(profile.id):QList<Server>{};
            const auto subscriptions=profileRepository_?profileRepository_->subscriptions(profile.id):QList<Subscription>{};
            auto* name=new QTableWidgetItem(profile.name);name->setData(Qt::UserRole,profile.id.toString(QUuid::WithoutBraces));
            profilesOverviewTable_->setItem(row,0,name);profilesOverviewTable_->setItem(row,1,new QTableWidgetItem(QString::number(nodes.size())));
            profilesOverviewTable_->setItem(row,2,new QTableWidgetItem(QString::number(subscriptions.size())));
            if(profile.id.toString(QUuid::WithoutBraces)==selectedProfileId)selectedProfileRow=row;
        }
        if(selectedProfileRow>=0)profilesOverviewTable_->selectRow(selectedProfileRow);
        if(auto* search=findChild<QLineEdit*>(QStringLiteral("profileSearch")))applyTableFilter(profilesOverviewTable_,search->text());
    }
    if(profilesCardsGrid_){
        while(QLayoutItem* item=profilesCardsGrid_->takeAt(0)){
            if(QWidget* widget=item->widget())widget->deleteLater();
            delete item;
        }
        auto* profileSearch=findChild<QLineEdit*>(QStringLiteral("profileSearch"));
        const QString query=profileSearch?profileSearch->text().trimmed():QString();
        const QString selectedId=profilesOverviewTable_&&profilesOverviewTable_->currentRow()>=0&&profilesOverviewTable_->item(profilesOverviewTable_->currentRow(),0)
            ?profilesOverviewTable_->item(profilesOverviewTable_->currentRow(),0)->data(Qt::UserRole).toString():QString();
        const int viewportWidth=findChild<QScrollArea*>(QStringLiteral("profileCardsScroll"))
            ?findChild<QScrollArea*>(QStringLiteral("profileCardsScroll"))->viewport()->width():900;
        const int columns=qBound(1,(viewportWidth+12)/(300+12),3);
        int visibleIndex=0;
        for(int index=0;index<profiles.size();++index){
            const Profile profile=profiles.at(index);
            if(!profile.name.contains(query,Qt::CaseInsensitive))continue;
            const auto profileServers=profileRepository_?profileRepository_->servers(profile.id):QList<Server>{};
            int manualCount=0,subscriptionCount=0;
            for(const auto& server:profileServers){
                if(server.subscriptionId.isNull())++manualCount;
                else ++subscriptionCount;
            }
            const auto assigned=std::find_if(list.cbegin(),list.cend(),[&](const Instance& instance){return instance.profileId==profile.id;});
            const bool running=assigned!=list.cend()&&assigned->state==InstanceState::Running;
            auto* card=new QPushButton(profilesCardsGrid_->parentWidget());
            card->setObjectName(QStringLiteral("profileOverviewCard"));
            card->setProperty("profileId",profile.id.toString(QUuid::WithoutBraces));
            card->setCursor(Qt::PointingHandCursor);
            card->setMinimumSize(260,104);
            card->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
            card->setContextMenuPolicy(Qt::CustomContextMenu);
            card->setProperty("selected",profile.id.toString(QUuid::WithoutBraces)==selectedId);
            card->setStyleSheet(QStringLiteral(
                "QPushButton#profileOverviewCard{background:palette(alternate-base);color:palette(button-text);border:1px solid palette(mid);border-radius:12px;text-align:left;padding:14px;}"
                "QPushButton#profileOverviewCard:hover{background:palette(button);border-color:palette(mid);}"
                "QPushButton#profileOverviewCard[selected=\"true\"]{background:rgba(91,140,255,0.14);border:1.5px solid palette(highlight);}"
            ));
            auto* cardLayout=new QVBoxLayout(card);cardLayout->setContentsMargins(2,2,2,2);cardLayout->setSpacing(8);
            auto* titleRow=new QHBoxLayout;
            auto* title=new QLabel(profile.name,card);title->setStyleSheet(QStringLiteral("font-size:14px;font-weight:700;color:palette(window-text);background:transparent;"));
            auto* status=new QLabel(running?QStringLiteral("● RUNNING"):QStringLiteral("○ STOPPED"),card);
            status->setStyleSheet(running?QStringLiteral("font-size:10px;font-weight:700;color:#3FCF8E;background:transparent;"):QStringLiteral("font-size:10px;font-weight:700;color:palette(text);background:transparent;"));
            titleRow->addWidget(title);titleRow->addStretch();titleRow->addWidget(status);cardLayout->addLayout(titleRow);
            auto* counts=new QLabel(QStringLiteral("%1 manual  ·  %2 from subscription  ·  Manual selection").arg(manualCount).arg(subscriptionCount),card);
            counts->setStyleSheet(QStringLiteral("font-size:11px;color:palette(text);background:transparent;"));
            auto* instanceName=new QLabel(assigned==list.cend()?QStringLiteral("No Instance assigned"):QStringLiteral("Instance  ·  %1").arg(assigned->name),card);
            instanceName->setStyleSheet(QStringLiteral("font-size:10px;color:palette(text);background:transparent;"));
            cardLayout->addWidget(counts);cardLayout->addWidget(instanceName);
            for(auto* label:card->findChildren<QLabel*>())label->setAttribute(Qt::WA_TransparentForMouseEvents);
            connect(card,&QPushButton::clicked,this,[this,id=profile.id]{
                for(int row=0;row<profilesOverviewTable_->rowCount();++row)
                    if(profilesOverviewTable_->item(row,0)&&QUuid(profilesOverviewTable_->item(row,0)->data(Qt::UserRole).toString())==id){
                        profilesOverviewTable_->setCurrentCell(row,0);profilesOverviewTable_->selectRow(row);break;
                    }
                for(int tab=10;tab<workspaceTabs_->count();++tab)
                    if(QUuid(workspaceTabs_->widget(tab)->property("profileId").toString())==id){workspaceTabs_->setCurrentIndex(tab);return;}
            });
            connect(card,&QWidget::customContextMenuRequested,this,[this,card,id=profile.id](const QPoint& point){
                const auto capabilities=profileContextCapabilities(profileRepository_.get(),id);
                QMenu menu(this);const auto actions=ui::addProfileContextActions(menu,capabilities.first,capabilities.second);
                const auto* chosen=menu.exec(card->mapToGlobal(point));if(!chosen)return;
                for(int row=0;row<profilesOverviewTable_->rowCount();++row)
                    if(profilesOverviewTable_->item(row,0)&&QUuid(profilesOverviewTable_->item(row,0)->data(Qt::UserRole).toString())==id){
                        profilesOverviewTable_->setCurrentCell(row,0);profilesOverviewTable_->selectRow(row);break;
                    }
                for(int tab=10;tab<workspaceTabs_->count();++tab)
                    if(QUuid(workspaceTabs_->widget(tab)->property("profileId").toString())==id){workspaceTabs_->setCurrentIndex(tab);break;}
                if(chosen==actions.open)return;
                if(chosen==actions.rename)editSelectedProfile();
                else if(chosen==actions.duplicate)duplicateSelectedProfile();
                else if(chosen==actions.addServer)addServer();
                else if(chosen==actions.refreshSubscriptions)refreshSubscriptions();
                else if(chosen==actions.testServers)testAllServerLatencies(id);
                else if(chosen==actions.testTunnels)testAllServerTunnels(id);
                else if(chosen==actions.remove)deleteSelectedProfile();
            });
            profilesCardsGrid_->addWidget(card,visibleIndex/columns,visibleIndex%columns);
            ++visibleIndex;
        }
    }
    if(trafficTable_){
        trafficTable_->setRowCount(list.size());
        for(int row=0;row<list.size();++row){
            const auto& item=list.at(row);const auto totals=trafficCounters_.value(item.id);
            trafficTable_->setItem(row,0,new QTableWidgetItem(item.name));trafficTable_->item(row,0)->setData(Qt::UserRole,item.id.toString(QUuid::WithoutBraces));
            trafficTable_->setItem(row,1,new QTableWidgetItem(instanceStateName(item.state)));
            const auto rates=trafficRates_.value(item.id);
            const bool hasStats=item.coreType==CoreType::Xray||item.coreType==CoreType::SingBox;
            trafficTable_->setItem(row,2,new QTableWidgetItem(hasStats?QString::number(rates.first/1024.0,'f',1):QStringLiteral("N/A")));
            trafficTable_->setItem(row,3,new QTableWidgetItem(hasStats?QString::number(rates.second/1024.0,'f',1):QStringLiteral("N/A")));
            trafficTable_->setItem(row,4,new QTableWidgetItem(hasStats?QString::number((totals.first+totals.second)/1024.0/1024.0,'f',2)+QStringLiteral(" MB"):QStringLiteral("N/A")));
        }
        if(auto* search=findChild<QLineEdit*>(QStringLiteral("trafficSearch")))applyTableFilter(trafficTable_,search->text());
    }
    if(logsInstanceSelector_){
        const QString current=logsInstanceSelector_->currentData().toString();const QSignalBlocker blocker(logsInstanceSelector_);
        logsInstanceSelector_->clear();
        for(const auto& item:list)logsInstanceSelector_->addItem(item.name,item.id.toString(QUuid::WithoutBraces));
        const int index=logsInstanceSelector_->findData(current);logsInstanceSelector_->setCurrentIndex(index>=0?index:0);
    }
    quint64 aggregateUp=0,aggregateDown=0;
    for(const auto& item:list){const auto rates=trafficRates_.value(item.id);aggregateUp+=rates.first;aggregateDown+=rates.second;}
    if(auto* label=findChild<QLabel*>(QStringLiteral("statusTraffic")))label->setText(QStringLiteral("↑ %1 KB/s   ↓ %2 KB/s").arg(aggregateUp/1024.0,0,'f',1).arg(aggregateDown/1024.0,0,'f',1));
    if(chainSummary_){
        if(!active)chainSummary_->setText(QStringLiteral("Select an Instance to inspect its current route."));
        else if(active->chainServerIds.isEmpty())chainSummary_->setText(QStringLiteral("%1 is using a single outbound server.\n\nChoose Configure Proxy Chain to build a multi-hop route.").arg(active->name));
        else{
            QStringList hops;int number=0;const auto nodes=profileRepository_?profileRepository_->servers(active->profileId):QList<Server>{};
            for(const auto& id:active->chainServerIds){++number;const auto it=std::find_if(nodes.cbegin(),nodes.cend(),[&](const Server& node){return node.id==id;});if(it!=nodes.cend())hops<<QStringLiteral("%1. %2  ·  %3  ·  %4:%5").arg(number).arg(it->name,it->protocol,it->address).arg(it->port);}
            chainSummary_->setText(QStringLiteral("Instance: %1\n%2 hops\n\n%3").arg(active->name).arg(hops.size()).arg(hops.join(QLatin1Char('\n'))));
        }
    }
}
void MainWindow::duplicateSelectedInstance(){const int row=instanceTable_->currentRow();if(row<0||!repository_)return;const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());const Instance* source=registry_.find(id);if(!source)return;PortAllocator allocator;const auto pair=allocator.findAvailable(registry_.all());if(!pair){QMessageBox::warning(this,QStringLiteral("No free ports"),QStringLiteral("No available port pair."));return;}Instance copy=*source;copy.id=QUuid::createUuid();copy.name=source->name+QStringLiteral(" Copy");copy.socksPort=pair->socks;copy.httpPort=pair->http;copy.state=InstanceState::Stopped;copy.autoStart=false;copy.profileId={};copy.serverId={};copy.chainServerIds.clear();QString error;if(!registry_.add(copy,&error)||!repository_->save(copy)){registry_.remove(copy.id);QMessageBox::warning(this,QStringLiteral("Duplicate failed"),error.isEmpty()?repository_->lastError():error);return;}refreshInstances();}
void MainWindow::editDnsRouting(){const int row=instanceTable_->currentRow();if(row<0||!repository_)return;const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());const Instance* current=registry_.find(id);if(!current)return;QDialog dialog(this);dialog.setWindowTitle(QStringLiteral("DNS & Routing — ")+current->name);dialog.resize(760,620);auto* layout=new QVBoxLayout(&dialog);layout->addWidget(new QLabel(QStringLiteral("DNS JSON object (Xray format)"),&dialog));auto* dns=new QPlainTextEdit(&dialog);dns->setLineWrapMode(QPlainTextEdit::NoWrap);dns->setPlainText(current->dnsJson);new JsonSyntaxHighlighter(dns->document());layout->addWidget(dns,1);layout->addWidget(new QLabel(QStringLiteral("Additional routing rules JSON array (default proxy rule remains active)"),&dialog));auto* routing=new QPlainTextEdit(&dialog);routing->setLineWrapMode(QPlainTextEdit::NoWrap);routing->setPlainText(current->routingRulesJson);new JsonSyntaxHighlighter(routing->document());layout->addWidget(routing,2);QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);layout->addWidget(&buttons);connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);if(dialog.exec()!=QDialog::Accepted)return;QJsonParseError de,re;const auto dd=QJsonDocument::fromJson(dns->toPlainText().toUtf8(),&de);const auto rd=QJsonDocument::fromJson(routing->toPlainText().toUtf8(),&re);if(de.error!=QJsonParseError::NoError||!dd.isObject()){QMessageBox::warning(this,QStringLiteral("Invalid DNS JSON"),de.errorString());return;}if(re.error!=QJsonParseError::NoError||!rd.isArray()){QMessageBox::warning(this,QStringLiteral("Invalid routing JSON"),re.errorString());return;}Instance updated=*current;updated.dnsJson=QString::fromUtf8(dd.toJson(QJsonDocument::Compact));updated.routingRulesJson=QString::fromUtf8(rd.toJson(QJsonDocument::Compact));QString error;if(!registry_.update(updated,&error)||!repository_->save(updated)){QMessageBox::warning(this,QStringLiteral("Save failed"),error.isEmpty()?repository_->lastError():error);return;}statusBar()->showMessage(QStringLiteral("DNS/routing saved. Restart Instance to apply."),7000);}
void MainWindow::toggleSelectedServerEnabled(){
    const QUuid pid=activeProfileId();if(pid.isNull()||!profileRepository_)return;auto* table=profileTables_.value(pid.toString(QUuid::WithoutBraces),nullptr);if(!table)return;
    QSet<int> rows;for(const auto* item:table->selectedItems())rows.insert(item->row());if(rows.isEmpty()&&table->currentRow()>=0)rows.insert(table->currentRow());if(rows.isEmpty())return;
    auto servers=profileRepository_->servers(pid);QSet<QUuid> selectedIds;for(const int row:rows){const auto* item=table->item(row,0);if(item)selectedIds.insert(QUuid(item->data(Qt::UserRole).toString()));}
    bool enableAll=false;for(const auto& server:servers)if(selectedIds.contains(server.id)&&!server.enabled)enableAll=true;
    if(!enableAll){
        for(const auto& instance:registry_.all())if(instance.profileId==pid&&(selectedIds.contains(instance.serverId)||std::any_of(instance.chainServerIds.cbegin(),instance.chainServerIds.cend(),[&](const QUuid& hop){return selectedIds.contains(hop);}))){
            QMessageBox::warning(this,QStringLiteral("Server assigned to an Instance"),QStringLiteral("Change the server assignment for Instance '%1' before disabling this server.").arg(instance.name));return;
        }
        QStringList dependentChains;
        for(const auto& chain:servers)if(chain.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0&&!selectedIds.contains(chain.id)){
            const auto definition=QJsonDocument::fromJson(chain.settingsJson.toUtf8()).object();
            for(const auto& hop:definition.value(QStringLiteral("serverIds")).toArray())if(selectedIds.contains(QUuid(hop.toString()))){dependentChains.append(chain.name);break;}
        }
        if(!dependentChains.isEmpty()){QMessageBox::warning(this,QStringLiteral("Server is used by a Proxy Chain"),
            QStringLiteral("Cannot disable these servers while they are used by: %1. Edit those Chains first.").arg(dependentChains.join(QStringLiteral(", "))));return;}
    }
    int changed=0;for(auto server:servers)if(selectedIds.contains(server.id)){server.enabled=enableAll;if(!profileRepository_->saveServer(server)){QMessageBox::warning(this,QStringLiteral("Update failed"),profileRepository_->lastError());return;}++changed;}
    refreshProfileServers(pid);statusBar()->showMessage(QStringLiteral("%1 selected server(s) %2.").arg(changed).arg(enableAll?QStringLiteral("enabled"):QStringLiteral("disabled")),5000);
}
void MainWindow::moveSelectedServer(int direction){
    const QUuid profileId=activeProfileId();if(profileId.isNull()||!profileRepository_)return;
    auto* table=profileTables_.value(profileId.toString(QUuid::WithoutBraces),nullptr);if(!table||table->currentRow()<0)return;
    const auto servers=profileRepository_->servers(profileId);const int row=table->currentRow();if(row<0||row>=servers.size())return;
    if(servers.at(row).pinned){
        QList<QUuid> pinnedIds;for(const auto& server:servers)if(server.pinned)pinnedIds.append(server.id);
        const int pinnedIndex=pinnedIds.indexOf(servers.at(row).id);const int target=pinnedIndex+direction;
        if(target<0||target>=pinnedIds.size())return;
        pinnedIds.swapItemsAt(pinnedIndex,target);
        if(!profileRepository_->reorderPinnedServers(profileId,pinnedIds)){QMessageBox::warning(this,QStringLiteral("Reorder pinned servers"),profileRepository_->lastError());return;}
        refreshProfileServers(profileId);return;
    }
    QList<Server> unpinned;for(const auto& server:servers)if(!server.pinned)unpinned.append(server);
    const auto current=std::find_if(unpinned.begin(),unpinned.end(),[&](const Server& server){return server.id==servers.at(row).id;});
    if(current==unpinned.end())return;const int unpinnedIndex=static_cast<int>(std::distance(unpinned.begin(),current));const int target=unpinnedIndex+direction;
    if(target<0||target>=unpinned.size())return;
    unpinned.swapItemsAt(unpinnedIndex,target);
    for(int index=0;index<unpinned.size();++index){unpinned[index].sortOrder=index;if(!profileRepository_->saveServer(unpinned.at(index))){QMessageBox::warning(this,QStringLiteral("Reorder failed"),profileRepository_->lastError());return;}}
    refreshProfileServers(profileId);
}

void MainWindow::restoreData(const QString& selectedPath){
    if(databasePath_.isEmpty()||!repository_||!profileRepository_)return;
    for(const auto& instance:registry_.all())if(instance.state!=InstanceState::Stopped&&instance.state!=InstanceState::Failed){QMessageBox::warning(this,QStringLiteral("Stop Instances first"),QStringLiteral("Stop every running Instance before restoring a backup."));return;}
    const QUrl sourceUrl(selectedPath);const QString source=selectedPath.isEmpty()?QFileDialog::getOpenFileName(this,QStringLiteral("Restore CoreDeck backup"),QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),QStringLiteral("SQLite database (*.sqlite *.db)")):(sourceUrl.isLocalFile()?sourceUrl.toLocalFile():selectedPath);
    if(source.isEmpty())return;
    const QString sourceFiles=source+QStringLiteral(".files");
    const bool hasFullFiles=QDir(sourceFiles).exists();
    if(hasFullFiles){
        QFile manifestFile(QDir(sourceFiles).filePath(QStringLiteral("manifest.json")));
        if(!manifestFile.open(QIODevice::ReadOnly)){QMessageBox::warning(this,QStringLiteral("Invalid backup"),QStringLiteral("The backup files folder has no readable manifest."));return;}
        QJsonParseError manifestError;const auto manifestDoc=QJsonDocument::fromJson(manifestFile.readAll(),&manifestError);
        const auto manifest=manifestDoc.object();
        if(manifestError.error!=QJsonParseError::NoError||manifest.value(QStringLiteral("format")).toString()!=QStringLiteral("CoreDeckBackup")||manifest.value(QStringLiteral("formatVersion")).toInt()!=1||
           !QDir(QDir(sourceFiles).filePath(QStringLiteral("instances"))).exists()||!QDir(QDir(sourceFiles).filePath(QStringLiteral("settings"))).exists()){
            QMessageBox::warning(this,QStringLiteral("Invalid backup"),QStringLiteral("The accompanying files folder is incomplete or is not a supported CoreDeck backup."));return;
        }
    }
    if(QFileInfo(source).absoluteFilePath()==QFileInfo(databasePath_).absoluteFilePath()){QMessageBox::warning(this,QStringLiteral("Invalid backup"),QStringLiteral("Select a backup file, not the active database."));return;}
    QSet<QString> tables;bool integrityOk=false;const QString validationName=QUuid::createUuid().toString(QUuid::WithoutBraces);
    {
        QSqlDatabase db=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),validationName);db.setDatabaseName(source);
        if(db.open()){
            QSqlQuery integrity(db);if(integrity.exec(QStringLiteral("PRAGMA integrity_check"))&&integrity.next())integrityOk=integrity.value(0).toString()==QStringLiteral("ok");integrity.finish();
            QSqlQuery query(db);if(query.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table'")))while(query.next())tables.insert(query.value(0).toString());query.finish();db.close();
        }
        db=QSqlDatabase();
    }
    QSqlDatabase::removeDatabase(validationName);
    if(!integrityOk||!tables.contains(QStringLiteral("instances"))||!tables.contains(QStringLiteral("profiles"))||!tables.contains(QStringLiteral("servers"))||!tables.contains(QStringLiteral("subscriptions"))){QMessageBox::warning(this,QStringLiteral("Invalid backup"),QStringLiteral("The selected file is corrupt or is not a complete CoreDeck backup."));return;}
    if(QMessageBox::question(this,QStringLiteral("Restore backup"),QStringLiteral("Replace all current CoreDeck data? A safety copy of the current database will be retained."))!=QMessageBox::Yes)return;
    const QString safety=databasePath_+QStringLiteral(".before-restore-")+QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss"))+QStringLiteral(".sqlite");
    const QString safetyFiles=safety+QStringLiteral(".files");
    if(!repository_->backupTo(safety)){QMessageBox::critical(this,QStringLiteral("Restore failed"),QStringLiteral("Could not create a consistent SQLite safety snapshot: ")+repository_->lastError());return;}
    if(hasFullFiles&&(!QDir().mkpath(safetyFiles)||
       !copyDirectoryTree(QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("instances")),QDir(safetyFiles).filePath(QStringLiteral("instances")))||
       !copyDirectoryTree(QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("settings")),QDir(safetyFiles).filePath(QStringLiteral("settings"))))){
        QFile::remove(safety);QDir(safetyFiles).removeRecursively();
        QMessageBox::critical(this,QStringLiteral("Restore failed"),QStringLiteral("Could not create a safety copy of current Instance files and settings."));return;
    }
    profileRepository_.reset();repository_.reset();databaseConnection_.reset();
    const auto reopenDatabase=[this]{
        databaseConnection_=std::make_unique<DatabaseConnection>(databasePath_);
        if(!databaseConnection_->isOpen())return false;
        repository_=std::make_unique<InstanceRepository>(databaseConnection_->database());
        profileRepository_=std::make_unique<ProfileRepository>(databaseConnection_->database());
        return repository_->isOpen()&&profileRepository_->isOpen();
    };
    const auto restoreSafety=[&]{
        profileRepository_.reset();repository_.reset();databaseConnection_.reset();
        QFile::remove(databasePath_+QStringLiteral("-wal"));QFile::remove(databasePath_+QStringLiteral("-shm"));QFile::remove(databasePath_);
        QFile::copy(safety,databasePath_);
        return reopenDatabase();
    };
    QFile::remove(databasePath_+QStringLiteral("-wal"));QFile::remove(databasePath_+QStringLiteral("-shm"));QFile::remove(databasePath_);
    if(!QFile::copy(source,databasePath_)){
        const bool recovered=restoreSafety();
        QMessageBox::critical(this,QStringLiteral("Restore failed"),recovered?QStringLiteral("Backup could not be copied; the previous database was restored."):QStringLiteral("Backup copy failed and automatic recovery could not reopen the safety snapshot: %1").arg(safety));return;
    }
    if(!reopenDatabase()){
        const bool recovered=restoreSafety();
        QMessageBox::critical(this,QStringLiteral("Restore failed"),recovered?QStringLiteral("The backup could not be opened. The previous database was restored from: %1").arg(safety):QStringLiteral("The backup and safety snapshot could not be reopened. Preserve this file for manual recovery: %1").arg(safety));return;
    }
    if(hasFullFiles){
        const QString dataRoot=StoragePaths::dataDirectory();
        const bool filesRestored=replaceDirectoryTree(QDir(sourceFiles).filePath(QStringLiteral("instances")),QDir(dataRoot).filePath(QStringLiteral("instances")))&&
            replaceDirectoryTree(QDir(sourceFiles).filePath(QStringLiteral("settings")),QDir(dataRoot).filePath(QStringLiteral("settings")));
        if(!filesRestored){
            const bool dbRecovered=restoreSafety();
            const bool filesRecovered=replaceDirectoryTree(QDir(safetyFiles).filePath(QStringLiteral("instances")),QDir(dataRoot).filePath(QStringLiteral("instances")))&&
                replaceDirectoryTree(QDir(safetyFiles).filePath(QStringLiteral("settings")),QDir(dataRoot).filePath(QStringLiteral("settings")));
            QMessageBox::critical(this,QStringLiteral("Restore failed"),dbRecovered&&filesRecovered?
                QStringLiteral("Backup files could not be restored. The previous database, configs, logs and settings were recovered.") :
                QStringLiteral("Restore failed and automatic recovery was incomplete. Preserve the safety files at: %1").arg(safetyFiles));return;
        }
    }
    if(!repository_->resetTransientStates()){QMessageBox::warning(this,QStringLiteral("Restore warning"),repository_->lastError());}
    registry_=InstanceRegistry{};for(const auto& item:repository_->all()){QString error;if(!registry_.add(item,&error))QMessageBox::warning(this,QStringLiteral("Invalid restored Instance"),error);}
    for(int i=workspaceTabs_->count()-1;i>=10;--i){QWidget* page=workspaceTabs_->widget(i);workspaceTabs_->removeTab(i);page->deleteLater();}
    profileTables_.clear();profilePinnedLists_.clear();subscriptionTables_.clear();loadProfiles();refreshInstances();
    QMessageBox::information(this,QStringLiteral("Restore complete"),hasFullFiles?QStringLiteral("Complete backup restored. Previous database and file safety copies: %1").arg(safety):QStringLiteral("Database backup restored. Previous database safety copy: %1").arg(safety));
}
void MainWindow::pollTrafficStats(){
    for(const auto& instance:registry_.all()){
        if(instance.coreType==CoreType::SingBox){
            if(instance.state==InstanceState::Running)startSingBoxTrafficStream(instance);
            else stopSingBoxTrafficStream(instance.id);
        }else if(instance.state!=InstanceState::Running){
            trafficRates_.insert(instance.id,qMakePair(quint64(0),quint64(0)));
        }
    }
    if(statsProcess_&&statsProcess_->state()!=QProcess::NotRunning){updateTrafficPresentation();return;}
    statsQueue_.clear();
    for(const auto& instance:registry_.all())
        if(instance.state==InstanceState::Running&&instance.coreType==CoreType::Xray)statsQueue_.enqueue(instance.id);
    runNextTrafficStats();updateTrafficPresentation();
}
void MainWindow::updateTrafficChart(){
    quint64 upload=0,download=0;
    for(const auto& item:registry_.all()){
        const auto rates=trafficRates_.value(item.id);
        upload+=rates.first;download+=rates.second;
    }
    for(auto* child:findChildren<QWidget*>())
        if(auto* chart=dynamic_cast<BandwidthChart*>(child))chart->setTraffic(upload,download);
}

void MainWindow::updateTrafficPresentation(){
    addDailyTraffic(0,0);
    const auto instances=registry_.all();
    auto setCell=[](QTableWidget* table,int row,int column,const QString& value){
        if(auto* cell=table->item(row,column)){
            if(cell->text()!=value)cell->setText(value);
        }else table->setItem(row,column,new QTableWidgetItem(value));
    };
    for(const auto& instance:instances){
        const auto totals=trafficCounters_.value(instance.id);
        const auto rates=trafficRates_.value(instance.id);
        if(auto* label=instanceTrafficTotalsLabels_.value(instance.id,nullptr)){
            const bool hasTrafficStats=instance.coreType==CoreType::Xray||instance.coreType==CoreType::SingBox;
            label->setText(hasTrafficStats?QStringLiteral("%1 / %2").arg(formatTrafficBytes(totals.first),formatTrafficBytes(totals.second)):QStringLiteral("N/A"));
        }
        if(auto* label=instanceTrafficRateLabels_.value(instance.id,nullptr)){
            const bool hasTrafficStats=instance.coreType==CoreType::Xray||instance.coreType==CoreType::SingBox;
            label->setText(hasTrafficStats?QStringLiteral("↑ %1/s     ↓ %2/s").arg(formatTrafficBytes(rates.first),formatTrafficBytes(rates.second)):QStringLiteral("N/A"));
        }
    }
    if(instanceTable_){
        for(int row=0;row<instanceTable_->rowCount();++row){
            if(!instanceTable_->item(row,0))continue;
            const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());
            const auto totals=trafficCounters_.value(id);
            setCell(instanceTable_,row,8,QString::number(totals.first));
            setCell(instanceTable_,row,9,QString::number(totals.second));
        }
    }
    if(trafficTable_){
        for(int row=0;row<trafficTable_->rowCount();++row){
            if(!trafficTable_->item(row,0))continue;
            const QUuid id(trafficTable_->item(row,0)->data(Qt::UserRole).toString());
            const Instance* instance=registry_.find(id);if(!instance)continue;
            const auto totals=trafficCounters_.value(id);
            const auto rates=trafficRates_.value(id);
            const bool hasStats=instance->coreType==CoreType::Xray||instance->coreType==CoreType::SingBox;
            setCell(trafficTable_,row,2,hasStats?QString::number(rates.first/1024.0,'f',1):QStringLiteral("N/A"));
            setCell(trafficTable_,row,3,hasStats?QString::number(rates.second/1024.0,'f',1):QStringLiteral("N/A"));
            setCell(trafficTable_,row,4,hasStats?QString::number((totals.first+totals.second)/1024.0/1024.0,'f',2)+QStringLiteral(" MB"):QStringLiteral("N/A"));
        }
    }
    const int activeRow=instanceTable_?instanceTable_->currentRow():-1;
    const Instance* active=activeRow>=0&&instanceTable_->item(activeRow,0)
        ?registry_.find(QUuid(instanceTable_->item(activeRow,0)->data(Qt::UserRole).toString())):nullptr;
    if(auto* label=findChild<QLabel*>(QStringLiteral("activeTrafficValue"))){
        const auto totals=active?trafficCounters_.value(active->id):QPair<quint64,quint64>{0,0};
        const bool hasStats=active&&(active->coreType==CoreType::Xray||active->coreType==CoreType::SingBox);
        label->setText(!active?QStringLiteral("No active Instance")
            :(hasStats?QStringLiteral("↑ %1 B     ↓ %2 B").arg(totals.first).arg(totals.second):QStringLiteral("Traffic statistics unavailable for this core")));
    }
    quint64 aggregateUp=0,aggregateDown=0;
    for(const auto& instance:instances){
        const auto rates=trafficRates_.value(instance.id);
        aggregateUp+=rates.first;aggregateDown+=rates.second;
    }
    if(auto* label=findChild<QLabel*>(QStringLiteral("statusTraffic")))
        label->setText(QStringLiteral("↑ %1 KB/s   ↓ %2 KB/s").arg(aggregateUp/1024.0,0,'f',1).arg(aggregateDown/1024.0,0,'f',1));
    updateTrafficChart();
}

void MainWindow::startSingBoxTrafficStream(const Instance& instance){
    if(!trafficNetworkManager_||instance.coreType!=CoreType::SingBox||
       instance.state!=InstanceState::Running||trafficReplies_.contains(instance.id)||
       trafficStreamFailures_.value(instance.id)>=5)return;
    const QString apiSecret=singBoxApiSecrets_.value(instance.id);
    if(apiSecret.isEmpty())return;
    const quint16 controllerPort=static_cast<quint16>(instance.socksPort+20000);
    QNetworkRequest request(QUrl(QStringLiteral("http://127.0.0.1:%1/traffic").arg(controllerPort)));
    request.setRawHeader("Accept","application/json");
    request.setRawHeader("Authorization",QByteArray("Bearer ")+apiSecret.toUtf8());
    QNetworkReply* reply=trafficNetworkManager_->get(request);
    trafficReplies_.insert(instance.id,reply);
    trafficBuffers_.insert(instance.id,QByteArray{});
    connect(reply,&QNetworkReply::readyRead,this,[this,id=instance.id,reply]{
        if(trafficReplies_.value(id)!=reply)return;
        auto buffer=trafficBuffers_.find(id);
        if(buffer==trafficBuffers_.end())return;
        buffer.value().append(reply->readAll());
        if(buffer.value().size()>65536)buffer.value().clear();
        while(true){
            const qsizetype newline=buffer.value().indexOf('\n');
            if(newline<0)break;
            const QByteArray payload=buffer.value().left(newline).trimmed();
            buffer.value().remove(0,newline+1);
            if(payload.isEmpty())continue;
            const SingBoxTrafficSample sample=parseSingBoxTrafficSample(payload);
            if(!sample.valid)continue;
            trafficStreamFailures_.remove(id);
            const auto previous=trafficCounters_.value(id);
            trafficCounters_.insert(id,qMakePair(previous.first+sample.upload,previous.second+sample.download));
            addDailyTraffic(sample.upload,sample.download);
            const qint64 now=QDateTime::currentMSecsSinceEpoch();
            const qint64 elapsed=now-trafficSampleTimes_.value(id,now);
            const quint64 upRate=elapsed>0?sample.upload*1000/static_cast<quint64>(elapsed):sample.upload;
            const quint64 downRate=elapsed>0?sample.download*1000/static_cast<quint64>(elapsed):sample.download;
            trafficSampleTimes_.insert(id,now);
            trafficRates_.insert(id,qMakePair(upRate,downRate));
            updateTrafficPresentation();
        }
    });
    const qint64 lastSampleBeforeRequest=trafficSampleTimes_.value(instance.id,0);
    QTimer::singleShot(5000,reply,[this,id=instance.id,reply,lastSampleBeforeRequest]{
        if(trafficReplies_.value(id)==reply&&trafficSampleTimes_.value(id,0)==lastSampleBeforeRequest)
            reply->abort();
    });
    connect(reply,&QNetworkReply::finished,this,[this,id=instance.id,reply]{
        const bool wasCurrent=trafficReplies_.value(id)==reply;
        int failures=trafficStreamFailures_.value(id);
        if(wasCurrent){
            trafficReplies_.remove(id);trafficBuffers_.remove(id);
            trafficRates_.insert(id,qMakePair(quint64(0),quint64(0)));
            failures=trafficStreamFailures_.value(id)+1;
            trafficStreamFailures_.insert(id,failures);
            updateTrafficPresentation();
        }
        const int httpStatus=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QString networkError=reply->errorString();
        reply->deleteLater();
        const Instance* current=registry_.find(id);
        if(wasCurrent&&current&&current->state==InstanceState::Running&&current->coreType==CoreType::SingBox){
            if(failures<5){
                QTimer::singleShot(1500,this,[this,id]{
                    const Instance* active=registry_.find(id);
                    if(active&&active->state==InstanceState::Running&&active->coreType==CoreType::SingBox)
                        startSingBoxTrafficStream(*active);
                });
            }else{
                statusBar()->showMessage(QStringLiteral("%1: sing-box traffic API unavailable (HTTP %2): %3")
                    .arg(current->name).arg(httpStatus).arg(networkError),10000);
                QTimer::singleShot(30000,this,[this,id]{
                    trafficStreamFailures_.remove(id);
                    const Instance* active=registry_.find(id);
                    if(active&&active->state==InstanceState::Running&&active->coreType==CoreType::SingBox)
                        startSingBoxTrafficStream(*active);
                });
            }
        }
    });
}

void MainWindow::stopSingBoxTrafficStream(const QUuid& id){
    QNetworkReply* reply=trafficReplies_.take(id);
    trafficBuffers_.remove(id);trafficStreamFailures_.remove(id);
    const auto previous=trafficRates_.value(id);
    trafficRates_.insert(id,qMakePair(quint64(0),quint64(0)));
    if(reply){reply->abort();reply->deleteLater();}
    if(previous.first||previous.second)updateTrafficPresentation();
}

void MainWindow::runNextTrafficStats(){
    if(statsProcess_&&statsProcess_->state()!=QProcess::NotRunning)return;
    if(statsQueue_.isEmpty()){updateTrafficChart();return;}
    const QUuid id=statsQueue_.dequeue();
    const Instance* instance=registry_.find(id);
    if(!instance||instance->state!=InstanceState::Running||instance->coreType!=CoreType::Xray){
        QTimer::singleShot(0,this,[this]{runNextTrafficStats();});return;
    }
    const QString executable=XrayAdapter().findExecutable(QCoreApplication::applicationDirPath());
    if(executable.isEmpty()){trafficRates_.insert(id,qMakePair(quint64(0),quint64(0)));QTimer::singleShot(0,this,[this]{runNextTrafficStats();});return;}
    auto* process=new QProcess(this);statsProcess_=process;
    const QString api=QStringLiteral("127.0.0.1:%1").arg(instance->socksPort+20000);
    connect(process,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this,process,id](int code,QProcess::ExitStatus){
        const QString output=QString::fromUtf8(process->readAllStandardOutput()+process->readAllStandardError());
        if(code==0){
            quint64 up=0,down=0;bool foundCounter=false;
            const QRegularExpression expression(QStringLiteral("name: *\"([^\"]+)\" *,? *value: *(\\d+)"));
            auto matches=expression.globalMatch(output);
            while(matches.hasNext()){
                const auto match=matches.next();bool ok=false;
                const quint64 value=match.captured(2).toULongLong(&ok);if(!ok)continue;
                if(match.captured(1).contains(QStringLiteral("traffic>>>uplink"))){up+=value;foundCounter=true;}
                if(match.captured(1).contains(QStringLiteral("traffic>>>downlink"))){down+=value;foundCounter=true;}
            }
            if(foundCounter){
                const auto previousRaw=trafficCoreCounters_.value(id);
                const auto previousSession=trafficCounters_.value(id);
                const quint64 uploadDelta=up>=previousRaw.first?up-previousRaw.first:up;
                const quint64 downloadDelta=down>=previousRaw.second?down-previousRaw.second:down;
                addDailyTraffic(uploadDelta,downloadDelta);
                const qint64 now=QDateTime::currentMSecsSinceEpoch();
                const qint64 elapsed=now-trafficSampleTimes_.value(id,now);
                const quint64 upRate=elapsed>0&&up>=previousRaw.first?(up-previousRaw.first)*1000/static_cast<quint64>(elapsed):0;
                const quint64 downRate=elapsed>0&&down>=previousRaw.second?(down-previousRaw.second)*1000/static_cast<quint64>(elapsed):0;
                trafficSampleTimes_.insert(id,now);
                trafficRates_.insert(id,qMakePair(upRate,downRate));
                trafficCoreCounters_.insert(id,qMakePair(up,down));
                trafficCounters_.insert(id,qMakePair(previousSession.first+uploadDelta,previousSession.second+downloadDelta));
                updateTrafficPresentation();
            }
        }
        if(statsProcess_==process)statsProcess_=nullptr;
        process->deleteLater();QTimer::singleShot(100,this,[this]{runNextTrafficStats();});
    });
    connect(process,&QProcess::errorOccurred,this,[this,process,id](QProcess::ProcessError){
        if(statsProcess_==process)statsProcess_=nullptr;
        trafficRates_.insert(id,qMakePair(quint64(0),quint64(0)));
        process->deleteLater();QTimer::singleShot(100,this,[this]{runNextTrafficStats();});
    });
    process->start(executable,{QStringLiteral("api"),QStringLiteral("statsquery"),QStringLiteral("--server=")+api,QStringLiteral("-pattern"),QStringLiteral("traffic>>>")});
}
void MainWindow::backupData(const QString& selectedPath){
    if(!repository_||!repository_->isOpen())return;
    const QUrl backupUrl(selectedPath);const QString path=selectedPath.isEmpty()?QFileDialog::getSaveFileName(this,QStringLiteral("Backup CoreDeck"),QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)+QStringLiteral("/CoreDeck-backup.sqlite"),QStringLiteral("CoreDeck backup (*.sqlite)")):(backupUrl.isLocalFile()?backupUrl.toLocalFile():selectedPath);
    if(path.isEmpty())return;
    const QString filesPath=path+QStringLiteral(".files");
    if(QFileInfo::exists(path)||QFileInfo::exists(filesPath)){
        if(QMessageBox::question(this,QStringLiteral("Overwrite backup"),QStringLiteral("Replace the selected backup and its accompanying files?"))!=QMessageBox::Yes)return;
        if(QFileInfo::exists(path)&&!QFile::remove(path)){QMessageBox::critical(this,QStringLiteral("Backup failed"),QStringLiteral("Could not replace the existing database backup."));return;}
        QDir oldFiles(filesPath);if(oldFiles.exists()&&!oldFiles.removeRecursively()){QMessageBox::critical(this,QStringLiteral("Backup failed"),QStringLiteral("Could not replace the existing backup files."));return;}
    }
    if(!repository_->backupTo(path)){QMessageBox::critical(this,QStringLiteral("Backup failed"),repository_->lastError());return;}
    const QString dataRoot=StoragePaths::dataDirectory();
    if(!QDir().mkpath(filesPath)||!copyDirectoryTree(QDir(dataRoot).filePath(QStringLiteral("instances")),QDir(filesPath).filePath(QStringLiteral("instances")))||
       !copyDirectoryTree(QDir(dataRoot).filePath(QStringLiteral("settings")),QDir(filesPath).filePath(QStringLiteral("settings")))){
        QFile::remove(path);QDir(filesPath).removeRecursively();
        QMessageBox::critical(this,QStringLiteral("Backup failed"),QStringLiteral("The SQLite snapshot was created, but Instance files or settings could not be copied. The incomplete backup was removed."));return;
    }
    QJsonObject manifest{{QStringLiteral("format"),QStringLiteral("CoreDeckBackup")},{QStringLiteral("formatVersion"),1},
        {QStringLiteral("createdUtc"),QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
        {QStringLiteral("applicationVersion"),QCoreApplication::applicationVersion()}};
    QSaveFile manifestFile(QDir(filesPath).filePath(QStringLiteral("manifest.json")));
    const QByteArray manifestBytes=QJsonDocument(manifest).toJson(QJsonDocument::Indented);
    if(!manifestFile.open(QIODevice::WriteOnly)||manifestFile.write(manifestBytes)!=manifestBytes.size()||!manifestFile.commit()){
        QFile::remove(path);QDir(filesPath).removeRecursively();
        QMessageBox::critical(this,QStringLiteral("Backup failed"),QStringLiteral("Could not write the backup manifest."));return;
    }
    QMessageBox::information(this,QStringLiteral("Backup complete"),QStringLiteral("Complete backup saved:\n%1\nIncludes the SQLite database, per-Instance configs/logs and application settings. Keep the .files folder beside the .sqlite file.").arg(path));
}
void MainWindow::addInstance(){if(!repository_||!repository_->isOpen())return;PortAllocator allocator;const auto pair=allocator.findAvailable(registry_.all());if(!pair){QMessageBox::critical(this,QStringLiteral("No free ports"),QStringLiteral("No available adjacent port pair found."));return;}Instance x;x.name=QStringLiteral("New Instance");x.socksPort=pair->socks;x.httpPort=pair->http;QSettings preferences;const int defaultCore=preferences.value(QStringLiteral("cores/defaultType"),static_cast<int>(CoreType::Xray)).toInt();if(defaultCore==static_cast<int>(CoreType::SingBox))x.coreType=CoreType::SingBox;editInstanceSettings(x,true);}
void MainWindow::editInstanceSettings(Instance value,bool creating){
    if(!repository_||!profileRepository_)return;
    QDialog dialog(this);dialog.setWindowTitle(creating?QStringLiteral("Create Instance"):QStringLiteral("Edit Instance"));dialog.resize(620,560);
    auto* outer=new QVBoxLayout(&dialog);auto* form=new QFormLayout;outer->addLayout(form);
    QLineEdit name(&dialog);name.setText(creating?QString():value.name);
    QComboBox core(&dialog);core.addItem(QStringLiteral("Xray"),static_cast<int>(CoreType::Xray));core.addItem(QStringLiteral("sing-box"),static_cast<int>(CoreType::SingBox));core.addItem(QStringLiteral("External"),static_cast<int>(CoreType::External));core.setCurrentIndex(core.findData(static_cast<int>(value.coreType)));
    QSpinBox socks(&dialog),http(&dialog);socks.setRange(1,45535);http.setRange(1,65535);socks.setValue(value.socksPort);http.setValue(value.httpPort);
    QComboBox profiles(&dialog),servers(&dialog);profiles.addItem(QStringLiteral("No Profile selected"),QString());
    for(const auto& p:profileRepository_->profiles())profiles.addItem(p.name,p.id.toString(QUuid::WithoutBraces));
    int pi=profiles.findData(value.profileId.toString(QUuid::WithoutBraces));if(pi<0&&!activeProfileId().isNull())pi=profiles.findData(activeProfileId().toString(QUuid::WithoutBraces));profiles.setCurrentIndex(qMax(0,pi));
    auto selectedProfile=[&](){return QUuid(profiles.currentData().toString());};
    auto populateServers=[&](){
        servers.clear();servers.addItem(QStringLiteral("No server selected"),QString());
        const auto pid=selectedProfile();if(pid.isNull())return;
        for(const auto& server:profileRepository_->servers(pid))if(server.enabled){
            QString label=server.name+QStringLiteral("  ·  ")+server.protocol.toUpper();
            if(server.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0){
                const auto definition=QJsonDocument::fromJson(server.settingsJson.toUtf8()).object();
                label+=QStringLiteral("  ·  %1 hops").arg(definition.value(QStringLiteral("serverIds")).toArray().size());
            }else label+=QStringLiteral("  ·  ")+server.address+QLatin1Char(':')+QString::number(server.port);
            servers.addItem(label,server.id.toString(QUuid::WithoutBraces));
        }
    };
    populateServers();int si=servers.findData(value.serverId.toString(QUuid::WithoutBraces));servers.setCurrentIndex(qMax(0,si));
    QObject::connect(&profiles,qOverload<int>(&QComboBox::currentIndexChanged),&dialog,[&](int){populateServers();});
    QCheckBox autoStart(&dialog);autoStart.setChecked(value.autoStart);
    form->addRow(QStringLiteral("Instance name"),&name);form->addRow(QStringLiteral("Core"),&core);form->addRow(QStringLiteral("Profile"),&profiles);form->addRow(QStringLiteral("Server or Proxy Chain from selected Profile"),&servers);form->addRow(QStringLiteral("SOCKS port"),&socks);form->addRow(QStringLiteral("HTTP port"),&http);form->addRow(QStringLiteral("Start when CoreDeck launches"),&autoStart);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);outer->addWidget(buttons);QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if(dialog.exec()!=QDialog::Accepted)return;
    const QUuid previousProfileId=value.profileId;const QUuid previousServerId=value.serverId;
    value.name=name.text().trimmed();value.coreType=static_cast<CoreType>(core.currentData().toInt());value.socksPort=static_cast<quint16>(socks.value());value.httpPort=static_cast<quint16>(http.value());value.autoStart=autoStart.isChecked();value.profileId=selectedProfile();value.serverId=QUuid(servers.currentData().toString());
    if(value.profileId.isNull()){value.serverId={};value.chainServerIds.clear();}
    else if(value.profileId!=previousProfileId||value.serverId!=previousServerId)value.chainServerIds.clear();
    const Instance* previousInstance=creating?nullptr:registry_.find(value.id);
    const bool profileAssignmentChanged=creating||!previousInstance||previousInstance->profileId!=value.profileId;
    if(profileAssignmentChanged&&!value.profileId.isNull()){
        for(const auto& existing:registry_.all()){
            if(existing.id!=value.id&&existing.profileId==value.profileId){
                QMessageBox::warning(this,QStringLiteral("Profile already has an Instance"),
                    QStringLiteral("The selected Profile already has Instance '%1'. Each Profile can be assigned to only one Instance.").arg(existing.name));
                return;
            }
        }
    }
    if(creating){QString error;if(!registry_.add(value,&error)){QMessageBox::warning(this,QStringLiteral("Invalid Instance"),error);return;}if(!repository_->save(value)){registry_.remove(value.id);QMessageBox::critical(this,QStringLiteral("Database error"),repository_->lastError());return;}}
    else{const Instance* old=registry_.find(value.id);if(!old)return;const Instance previous=*old;QString error;if(!registry_.update(value,&error)){QMessageBox::warning(this,QStringLiteral("Invalid Instance settings"),error);return;}if(!repository_->save(value)){registry_.update(previous);QMessageBox::critical(this,QStringLiteral("Cannot save Instance"),repository_->lastError());return;}}
    refreshInstances();
}

void MainWindow::toggleAutoStart(){
    const int row=instanceTable_->currentRow();if(row<0||!repository_)return;
    const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());const Instance* current=registry_.find(id);if(!current)return;
    Instance updated=*current;updated.autoStart=!updated.autoStart;QString error;
    if(!registry_.update(updated,&error)||!repository_->save(updated)){QMessageBox::warning(this,QStringLiteral("Cannot update Auto-start"),error.isEmpty()?repository_->lastError():error);return;}
    refreshInstances();statusBar()->showMessage(updated.name+(updated.autoStart?QStringLiteral(" will start when CoreDeck launches."):QStringLiteral(" will not start automatically.")),6000);
}

void MainWindow::editSelectedInstance(){const int row=instanceTable_->currentRow();if(row<0||!repository_)return;const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());const Instance* current=registry_.find(id);if(!current)return;if(current->state==InstanceState::Running||current->state==InstanceState::Starting||current->state==InstanceState::Stopping){QMessageBox::warning(this,QStringLiteral("Instance active"),QStringLiteral("Stop the Instance before editing its runtime settings."));return;}editInstanceSettings(*current,false);}
void MainWindow::removeSelectedInstance(){
    const int row=instanceTable_->currentRow();if(row<0)return;
    const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());
    const Instance* current=registry_.find(id);if(!current)return;
    const Instance instance=*current;
    if(instance.state!=InstanceState::Stopped&&instance.state!=InstanceState::Failed){
        QMessageBox::warning(this,QStringLiteral("Instance active"),QStringLiteral("Stop the Instance before removing it."));return;
    }
    const QString prompt=QStringLiteral("Remove Instance '%1'? Its generated configurations and local logs will also be deleted. This cannot be undone.").arg(instance.name);
    QSettings confirmations;if(confirmations.value(QStringLiteral("general/confirmDestructive"),true).toBool()&&QMessageBox::question(this,QStringLiteral("Remove Instance"),prompt,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    if(!processManager_.remove(id)){
        QMessageBox::warning(this,QStringLiteral("Instance process is active"),QStringLiteral("The runtime process has not fully stopped yet. Try again after it exits."));return;
    }
    if(!repository_||!repository_->remove(id)){
        QMessageBox::critical(this,QStringLiteral("Database error"),repository_?repository_->lastError():QStringLiteral("Database unavailable."));return;
    }
    QString error;
    if(!registry_.remove(id,&error)){QMessageBox::warning(this,QStringLiteral("Cannot remove"),error);return;}
    stopSingBoxTrafficStream(id);trafficReplies_.remove(id);trafficBuffers_.remove(id);trafficStreamFailures_.remove(id);singBoxApiSecrets_.remove(id);trafficCounters_.remove(id);trafficCoreCounters_.remove(id);trafficRates_.remove(id);trafficSampleTimes_.remove(id);
    crashRestartAttempts_.remove(id);egressInfo_.remove(id);egressRequests_.remove(id);
    const QString instanceDirectory=StoragePaths::instanceDirectory(id);
    QDir files(instanceDirectory);
    if(files.exists()&&!files.removeRecursively())
        statusBar()->showMessage(QStringLiteral("Instance removed, but its local files could not be fully deleted: ")+instanceDirectory,12000);
    const auto left=registry_.all();
    repository_->setSetting(QStringLiteral("last_active_instance"),left.isEmpty()?QString():left.first().id.toString());
    refreshInstances();
}
void MainWindow::loadProfiles(){if(!profileRepository_||!profileRepository_->isOpen())return;auto list=profileRepository_->profiles();if(list.isEmpty()){Profile x;x.name=QStringLiteral("Default");if(profileRepository_->saveProfile(x))list.append(x);}for(const auto& x:list)addProfileTab(x);}
void MainWindow::duplicateSelectedProfile(){
    const QUuid sourceId=activeProfileId();if(sourceId.isNull()||!profileRepository_)return;
    const auto profiles=profileRepository_->profiles();
    const auto profileIt=std::find_if(profiles.cbegin(),profiles.cend(),[&](const Profile& profile){return profile.id==sourceId;});
    if(profileIt==profiles.cend())return;
    Profile copy;
    const QString copyName=profileIt->name+QStringLiteral(" Copy");
    if(!profileRepository_->duplicateProfile(sourceId,copyName,&copy)){
        QMessageBox::warning(this,QStringLiteral("Duplicate Profile failed"),profileRepository_->lastError());return;
    }
    addProfileTab(copy);
    refreshInstances();
    for(int tab=0;workspaceTabs_&&tab<workspaceTabs_->count();++tab){
        QWidget* page=workspaceTabs_->widget(tab);
        if(page&&QUuid(page->property("profileId").toString())==copy.id){workspaceTabs_->setCurrentIndex(tab);break;}
    }
}
void MainWindow::deleteSelectedProfile(){
    const QUuid id=activeProfileId();if(id.isNull()||!profileRepository_)return;
    if(profileRepository_->profiles().size()<=1){QMessageBox::warning(this,QStringLiteral("Keep one Profile"),QStringLiteral("CoreDeck must retain at least one Profile."));return;}
    for(const auto& instance:registry_.all())if(instance.profileId==id){QMessageBox::warning(this,QStringLiteral("Profile in use"),instance.name+QStringLiteral(" still uses this Profile. Assign another Profile before deleting it."));return;}
    QSettings confirmations;if(confirmations.value(QStringLiteral("general/confirmDestructive"),true).toBool()&&QMessageBox::question(this,QStringLiteral("Delete Profile"),QStringLiteral("Delete this Profile and all of its servers and subscriptions?"))!=QMessageBox::Yes)return;
    if(!profileRepository_->removeProfile(id)){QMessageBox::warning(this,QStringLiteral("Cannot delete Profile"),profileRepository_->lastError());return;}
    const QString key=id.toString(QUuid::WithoutBraces);profileTables_.remove(key);profilePinnedLists_.remove(key);subscriptionTables_.remove(key);profileServerEmptyStates_.remove(key);profileSubscriptionEmptyStates_.remove(key);profileServerSearches_.remove(key);profileSubscriptionSearches_.remove(key);
    for(int i=10;i<workspaceTabs_->count();++i)if(QUuid(workspaceTabs_->widget(i)->property("profileId").toString())==id){QWidget* page=workspaceTabs_->widget(i);workspaceTabs_->removeTab(i);page->deleteLater();break;}refreshInstances();
}

void MainWindow::addProfileTab(const Profile& profile){
    auto* page=new QWidget(workspaceTabs_);auto* outer=new QVBoxLayout(page);
    outer->setContentsMargins(28,32,28,32);outer->setSpacing(16);
    auto* profileHeader=new QHBoxLayout;
    auto* profileTitle=new QLabel(profile.name,page);profileTitle->setObjectName(QStringLiteral("profileTitle_%1").arg(profile.id.toString(QUuid::WithoutBraces)));profileTitle->setStyleSheet(QStringLiteral("font-size:19px;font-weight:700;color:palette(window-text);"));
    profileTitle->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(profileTitle,&QWidget::customContextMenuRequested,this,[this,page,profileTitle,profileId=profile.id](const QPoint& point){
        auto selectProfile=[this,page]{for(int tab=0;tab<workspaceTabs_->count();++tab)if(workspaceTabs_->widget(tab)==page){workspaceTabs_->setCurrentIndex(tab);return true;}return false;};
        QMenu menu(this);const auto capabilities=profileContextCapabilities(profileRepository_.get(),profileId);const auto actions=ui::addProfileContextActions(menu,capabilities.first,capabilities.second);
        const auto* chosen=menu.exec(profileTitle->mapToGlobal(point));if(!chosen||!selectProfile())return;
        if(chosen==actions.open)return;else if(chosen==actions.rename)editSelectedProfile();else if(chosen==actions.duplicate)duplicateSelectedProfile();
        else if(chosen==actions.addServer)addServer();else if(chosen==actions.refreshSubscriptions)refreshSubscriptions();
        else if(chosen==actions.testServers)testAllServerLatencies(profileId);else if(chosen==actions.testTunnels)testAllServerTunnels(profileId);else if(chosen==actions.remove)deleteSelectedProfile();
    });
    auto* profileCaption=new QLabel(QStringLiteral("PROFILE WORKSPACE"),page);profileCaption->setStyleSheet(QStringLiteral("font-size:9px;font-weight:700;color:palette(text);"));
    auto* profileHeadingText=new QVBoxLayout;profileHeadingText->setSpacing(2);profileHeadingText->addWidget(profileTitle);profileHeadingText->addWidget(profileCaption);
    profileHeader->addLayout(profileHeadingText);profileHeader->addStretch();
    auto* renameProfileButton=new QPushButton(QStringLiteral("Rename"),page);
    auto* duplicateProfileButton=new QPushButton(QStringLiteral("Duplicate"),page);
    auto* deleteProfileButton=new QPushButton(QStringLiteral("Delete"),page);deleteProfileButton->setObjectName(QStringLiteral("dangerButton"));
    profileHeader->addWidget(renameProfileButton);profileHeader->addWidget(duplicateProfileButton);profileHeader->addWidget(deleteProfileButton);
    outer->addLayout(profileHeader);
    auto* assignedInstanceCard=new QPushButton(QStringLiteral("No Instance assigned — click to create one"),page);
    assignedInstanceCard->setObjectName(QStringLiteral("profileAssignedInstanceCard"));
    assignedInstanceCard->setMinimumHeight(64);assignedInstanceCard->setCursor(Qt::PointingHandCursor);
    assignedInstanceCard->setContextMenuPolicy(Qt::CustomContextMenu);
    assignedInstanceCard->setStyleSheet(QStringLiteral("QPushButton#profileAssignedInstanceCard{text-align:left;padding:12px 15px;background:palette(button);color:palette(button-text);border:1px solid palette(mid);border-radius:8px;font-weight:600;}QPushButton#profileAssignedInstanceCard:hover{background:palette(alternate-base);border-color:palette(highlight);}"));
    assignedInstanceCard->setProperty("profileId",profile.id.toString(QUuid::WithoutBraces));
    connect(assignedInstanceCard,&QPushButton::clicked,this,[this,assignedInstanceCard]{
        const QUuid id(assignedInstanceCard->property("instanceId").toString());
        if(!id.isNull()&&instanceSearch_&&!instanceSearch_->text().isEmpty())instanceSearch_->clear();
        if(id.isNull()){
            const QUuid profileId(assignedInstanceCard->property("profileId").toString());
            for(int tab=0;tab<workspaceTabs_->count();++tab)if(QUuid(workspaceTabs_->widget(tab)->property("profileId").toString())==profileId){workspaceTabs_->setCurrentIndex(tab);break;}
            addInstance();return;
        }
        for(int row=0;row<instanceTable_->rowCount();++row)if(instanceTable_->item(row,0)&&QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString())==id){workspaceTabs_->setCurrentIndex(1);instanceTable_->setCurrentCell(row,0);instanceTable_->selectRow(row);return;}
    });
    connect(assignedInstanceCard,&QWidget::customContextMenuRequested,this,[this,assignedInstanceCard](const QPoint& point){
        const QUuid id(assignedInstanceCard->property("instanceId").toString());
        const QUuid profileId(assignedInstanceCard->property("profileId").toString());
        QMenu menu(this);
        if(id.isNull()){
            auto* create=menu.addAction(QStringLiteral("Create Instance for this Profile…"));
            if(menu.exec(assignedInstanceCard->mapToGlobal(point))==create){
                for(int tab=0;tab<workspaceTabs_->count();++tab)if(QUuid(workspaceTabs_->widget(tab)->property("profileId").toString())==profileId){workspaceTabs_->setCurrentIndex(tab);break;}
                addInstance();
            }
            return;
        }
        const Instance* instance=registry_.find(id);if(!instance)return;
        auto select=[this,id]{if(instanceSearch_&&!instanceSearch_->text().isEmpty())instanceSearch_->clear();for(int row=0;row<instanceTable_->rowCount();++row)if(instanceTable_->item(row,0)&&QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString())==id){workspaceTabs_->setCurrentIndex(1);instanceTable_->setCurrentCell(row,0);instanceTable_->selectRow(row);return true;}return false;};
        auto* start=menu.addAction(QStringLiteral("Start"));auto* stop=menu.addAction(QStringLiteral("Stop"));auto* restart=menu.addAction(QStringLiteral("Restart"));menu.addSeparator();
        auto* edit=menu.addAction(QStringLiteral("Edit Instance…"));auto* logs=menu.addAction(QStringLiteral("View Logs"));auto* remove=menu.addAction(QStringLiteral("Remove Instance"));
        start->setEnabled(instanceActions::canStart(instance->state));
        stop->setEnabled(instanceActions::canStop(instance->state));
        restart->setEnabled(instanceActions::canRestart(instance->state));
        const auto* chosen=menu.exec(assignedInstanceCard->mapToGlobal(point));if(!chosen||!select())return;
        if(chosen==start)startSelectedInstance();else if(chosen==stop)stopSelectedInstance();else if(chosen==restart)restartSelectedInstance();else if(chosen==edit)editSelectedInstance();else if(chosen==logs)viewSelectedInstanceLogs();else if(chosen==remove)removeSelectedInstance();
    });
    outer->addWidget(assignedInstanceCard);
    connect(renameProfileButton,&QPushButton::clicked,this,[this]{editSelectedProfile();});
    connect(duplicateProfileButton,&QPushButton::clicked,this,[this]{duplicateSelectedProfile();});
    connect(deleteProfileButton,&QPushButton::clicked,this,[this]{deleteSelectedProfile();});
    auto* tabs=new QTabWidget(page);auto make=[tabs](const QStringList& headers){auto* t=new QTableWidget(tabs);t->setColumnCount(headers.size());t->setHorizontalHeaderLabels(headers);t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);t->setSelectionBehavior(QAbstractItemView::SelectRows);t->setSelectionMode(QAbstractItemView::SingleSelection);t->setEditTriggers(QAbstractItemView::NoEditTriggers);return t;};auto* servers=make({QStringLiteral("Server"),QStringLiteral("Protocol"),QStringLiteral("Address"),QStringLiteral("Port"),QStringLiteral("Enabled"),QStringLiteral("TCP latency")});connect(servers,&QTableWidget::cellDoubleClicked,this,[this](int,int){editSelectedServer();});
    servers->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(servers,&QWidget::customContextMenuRequested,this,[this,servers,profileId=profile.id](const QPoint& point){const int row=servers->rowAt(point.y());if(row<0)return;if(!servers->item(row,0)->isSelected())servers->selectRow(row);servers->setCurrentCell(row,0);const QUuid contextServerId(servers->item(row,0)->data(Qt::UserRole).toString());const auto profileServers=profileRepository_?profileRepository_->servers(profileId):QList<Server>{};const auto contextServer=std::find_if(profileServers.cbegin(),profileServers.cend(),[&](const Server& server){return server.id==contextServerId;});if(contextServer==profileServers.cend())return;const bool isPinned=contextServer->pinned;const bool isChain=contextServer->protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0;const Instance* ownerInstance=nullptr;for(const auto& instance:registry_.all())if(instance.profileId==profileId){ownerInstance=registry_.find(instance.id);break;}QMenu menu(this);const auto actions=ui::addServerContextActions(menu,isPinned,isChain,true);actions.edit->setEnabled(contextServer->subscriptionId.isNull()||isChain);actions.assign->setEnabled(ownerInstance&&(ownerInstance->state==InstanceState::Stopped||ownerInstance->state==InstanceState::Failed));actions.test->setEnabled(!isChain);actions.moveUp->setEnabled(row>0);actions.moveDown->setEnabled(row+1<servers->rowCount());actions.paste->setEnabled(!QApplication::clipboard()->text().trimmed().isEmpty());actions.testAll->setEnabled(!profileServers.isEmpty());auto* edit=actions.edit;auto* enabled=actions.toggleEnabled;auto* pin=actions.pin;auto* duplicate=actions.duplicate;auto* assign=actions.assign;auto* test=actions.test;auto* up=actions.moveUp;auto* down=actions.moveDown;auto* remove=actions.remove;auto* exportChain=actions.exportChain;auto* copy=actions.copy;auto* paste=actions.paste;auto* all=actions.testAll;const auto* chosen=menu.exec(servers->viewport()->mapToGlobal(point));if(chosen==edit)editSelectedServer();else if(chosen==enabled)toggleSelectedServerEnabled();else if(chosen==pin){if(profileRepository_&&profileRepository_->setServerPinned(contextServerId,!isPinned))refreshProfileServers(profileId);else if(profileRepository_)QMessageBox::warning(this,QStringLiteral("Pin server"),profileRepository_->lastError());}else if(chosen==duplicate){if(contextServer!=profileServers.cend()){Server copy=*contextServer;copy.id=QUuid::createUuid();copy.name+=QStringLiteral(" Copy");copy.subscriptionId={};copy.pinned=false;copy.pinnedOrder=0;copy.sortOrder=profileServers.isEmpty()?0:profileServers.last().sortOrder+1;if(profileRepository_->saveServer(copy))refreshProfileServers(profileId);else QMessageBox::warning(this,QStringLiteral("Duplicate server"),profileRepository_->lastError());}}else if(chosen==assign){const Instance* owner=nullptr;for(const auto& instance:registry_.all())if(instance.profileId==profileId){owner=registry_.find(instance.id);break;}if(!owner){QMessageBox::information(this,QStringLiteral("No Instance assigned"),QStringLiteral("Create an Instance for this Profile first."));}else if(owner->state!=InstanceState::Stopped&&owner->state!=InstanceState::Failed){QMessageBox::warning(this,QStringLiteral("Instance is running"),QStringLiteral("Stop the Profile Instance before changing its assigned server."));}else{Instance updated=*owner;updated.serverId=contextServerId;updated.chainServerIds.clear();if(repository_->save(updated)){registry_.update(updated);refreshInstances();}else QMessageBox::warning(this,QStringLiteral("Assignment failed"),repository_->lastError());}}else if(chosen==test){const auto* item=servers->item(row,0);if(item)testServerLatency(profileId,QUuid(item->data(Qt::UserRole).toString()));}else if(chosen==up)moveSelectedServer(-1);else if(chosen==down)moveSelectedServer(1);else if(chosen==remove)removeSelectedServer();else if(chosen==exportChain)exportProxyChain(profileId,contextServerId);else if(chosen==copy)copySelectedServer();else if(chosen==paste)pasteServers();else if(chosen==all)testAllServerLatencies(profileId);});servers->setSelectionMode(QAbstractItemView::ExtendedSelection);auto* subs=make({QStringLiteral("Subscription"),QStringLiteral("URL"),QStringLiteral("Enabled"),QStringLiteral("Interval (min)"),QStringLiteral("Last updated")});subs->setContextMenuPolicy(Qt::CustomContextMenu);connect(subs,&QWidget::customContextMenuRequested,this,[this,subs,profileId=profile.id](const QPoint& point){const int row=subs->rowAt(point.y());if(row<0)return;subs->setCurrentCell(row,0);subs->selectRow(row);QMenu menu(this);const QUuid subscriptionId(subs->item(row,0)->data(Qt::UserRole).toString());const auto records=profileRepository_?profileRepository_->subscriptions(QUuid(subs->property("profileId").toString())):QList<Subscription>{};const auto record=std::find_if(records.cbegin(),records.cend(),[&](const Subscription& item){return item.id==subscriptionId;});const Subscription* selectedSubscription=record!=records.cend()?&*record:nullptr;const auto actions=ui::addSubscriptionContextActions(menu,selectedSubscription,subscriptionsInFlight_.contains(subscriptionId));auto* edit=actions.edit;auto* toggle=actions.toggleEnabled;auto* refresh=actions.refresh;auto* remove=actions.remove;const auto* chosen=menu.exec(subs->viewport()->mapToGlobal(point));if(chosen==edit)editSelectedSubscription();else if(chosen==toggle&&record!=records.cend()){Subscription updated=*record;updated.enabled=!updated.enabled;if(profileRepository_->saveSubscription(updated))refreshProfileSubscriptions(updated.profileId);else QMessageBox::warning(this,QStringLiteral("Subscription update failed"),profileRepository_->lastError());}else if(chosen==refresh&&record!=records.cend())fetchSubscription(*record);else if(chosen==remove)removeSelectedSubscription();});auto* serversPage=new QWidget(tabs);auto* serversLayout=new QVBoxLayout(serversPage);serversLayout->setContentsMargins(8,8,8,8);
    auto* serverToolbar=new QHBoxLayout;
    auto* addNodeButton=new QPushButton(QStringLiteral("+ Add Server"),serversPage);addNodeButton->setObjectName(QStringLiteral("primaryButton"));
    auto* importNodesButton=new QPushButton(QStringLiteral("Import Links"),serversPage);
    auto* pasteNodesButton=new QPushButton(QStringLiteral("Paste"),serversPage);
    auto* testNodesButton=new QPushButton(QStringLiteral("Test All"),serversPage);
    auto* editNodeButton=new QPushButton(QStringLiteral("Edit"),serversPage);
    auto* removeNodeButton=new QPushButton(QStringLiteral("Remove"),serversPage);
    serverToolbar->addWidget(addNodeButton);serverToolbar->addWidget(importNodesButton);serverToolbar->addWidget(pasteNodesButton);
    serverToolbar->addWidget(testNodesButton);serverToolbar->addWidget(editNodeButton);serverToolbar->addWidget(removeNodeButton);serverToolbar->addStretch();
    auto* serverSearch=new QLineEdit(serversPage);serverSearch->setClearButtonEnabled(true);serverSearch->setMaximumWidth(320);serverSearch->setPlaceholderText(QStringLiteral("Search name, protocol, address or port…"));
    serverToolbar->addWidget(serverSearch);serversLayout->addLayout(serverToolbar);
    auto* serverEmptyState=new QLabel(QStringLiteral("No servers in this Profile yet. Use Add Server or Import Links to add your first connection."),serversPage);
    serverEmptyState->setObjectName(QStringLiteral("profileServerEmptyState"));serverEmptyState->setWordWrap(true);serverEmptyState->setAlignment(Qt::AlignCenter);serverEmptyState->setMinimumHeight(92);serverEmptyState->setStyleSheet(QStringLiteral("QLabel{padding:18px;color:palette(text);background:palette(alternate-base);border:1px dashed palette(mid);border-radius:8px;}"));
    serversLayout->addWidget(serverEmptyState);serversLayout->addWidget(servers,1);
    connect(addNodeButton,&QPushButton::clicked,this,[this]{addServer();});
    connect(importNodesButton,&QPushButton::clicked,this,[this]{importServerLinks();});
    connect(pasteNodesButton,&QPushButton::clicked,this,[this]{pasteServers();});
    connect(testNodesButton,&QPushButton::clicked,this,[this,profileId=profile.id]{testAllServerLatencies(profileId);});
    connect(editNodeButton,&QPushButton::clicked,this,[this]{editSelectedServer();});
    connect(removeNodeButton,&QPushButton::clicked,this,[this]{removeSelectedServer();});
    connect(serverSearch,&QLineEdit::textChanged,servers,[servers](const QString& query){applyTableFilter(servers,query);});
    auto* subscriptionsPage=new QWidget(tabs);auto* subscriptionsLayout=new QVBoxLayout(subscriptionsPage);subscriptionsLayout->setContentsMargins(8,8,8,8);
    auto* subscriptionToolbar=new QHBoxLayout;
    auto* addSubscriptionButton=new QPushButton(QStringLiteral("+ Add Subscription"),subscriptionsPage);addSubscriptionButton->setObjectName(QStringLiteral("primaryButton"));
    auto* editSubscriptionButton=new QPushButton(QStringLiteral("Edit"),subscriptionsPage);
    auto* refreshSubscriptionButton=new QPushButton(QStringLiteral("Refresh"),subscriptionsPage);
    auto* removeSubscriptionButton=new QPushButton(QStringLiteral("Remove"),subscriptionsPage);
    auto* pinnedHeading=new QLabel(QStringLiteral("PINNED SERVERS  ·  DRAG TO REORDER"),serversPage);
    pinnedHeading->setStyleSheet(QStringLiteral("font-size:9px;font-weight:700;color:palette(text);"));
    auto* pinnedList=new QListWidget(serversPage);pinnedList->setObjectName(QStringLiteral("pinnedServers_%1").arg(profile.id.toString(QUuid::WithoutBraces)));
    pinnedList->setMaximumHeight(118);pinnedList->setMinimumHeight(54);pinnedList->setDragDropMode(QAbstractItemView::InternalMove);
    pinnedList->setDefaultDropAction(Qt::MoveAction);pinnedList->setDragDropOverwriteMode(false);pinnedList->setDropIndicatorShown(true);
    pinnedList->setSelectionMode(QAbstractItemView::SingleSelection);pinnedList->setContextMenuPolicy(Qt::CustomContextMenu);
    pinnedList->setStyleSheet(QStringLiteral("QListWidget{background:palette(base);border:1px solid palette(mid);border-radius:7px;padding:3px;}QListWidget::item{padding:6px 8px;border-radius:4px;color:palette(text);}QListWidget::item:selected{background:palette(highlight);color:palette(highlighted-text);}"));
    serversLayout->insertWidget(1,pinnedHeading);serversLayout->insertWidget(2,pinnedList);
    connect(pinnedList->model(),&QAbstractItemModel::rowsMoved,this,[this,pinnedList,profileId=profile.id](const QModelIndex&,int,int,const QModelIndex&,int){
        if(!profileRepository_)return;QList<QUuid> order;
        for(int row=0;row<pinnedList->count();++row)order.append(QUuid(pinnedList->item(row)->data(Qt::UserRole).toString()));
        if(!profileRepository_->reorderPinnedServers(profileId,order)){QMessageBox::warning(this,QStringLiteral("Reorder pinned servers"),profileRepository_->lastError());refreshProfileServers(profileId);}else QTimer::singleShot(0,this,[this,profileId]{refreshProfileServers(profileId);});
    });
    connect(pinnedList,&QWidget::customContextMenuRequested,this,[this,pinnedList,profileId=profile.id](const QPoint& point){
        auto* item=pinnedList->itemAt(point);if(!item)return;const QUuid id(item->data(Qt::UserRole).toString());
        const auto profileServers=profileRepository_?profileRepository_->servers(profileId):QList<Server>{};
        const auto selectedServer=std::find_if(profileServers.cbegin(),profileServers.cend(),[&](const Server& server){return server.id==id;});
        const bool isChain=selectedServer!=profileServers.cend()&&selectedServer->protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0;
        QMenu menu(this);const auto actions=ui::addServerContextActions(menu,true,isChain,false);actions.edit->setEnabled(selectedServer->subscriptionId.isNull()||isChain);auto* unpin=actions.pin;auto* edit=actions.edit;auto* exportChain=actions.exportChain;auto* remove=actions.remove;
        const auto* chosen=menu.exec(pinnedList->mapToGlobal(point));
        if(chosen==exportChain){exportProxyChain(profileId,id);return;}
        if(chosen==unpin){if(profileRepository_&&profileRepository_->setServerPinned(id,false))refreshProfileServers(profileId);else if(profileRepository_)QMessageBox::warning(this,QStringLiteral("Unpin server"),profileRepository_->lastError());return;}
        if(chosen==edit||chosen==remove){
            auto* table=profileTables_.value(profileId.toString(QUuid::WithoutBraces),nullptr);
            if(table)for(int row=0;row<table->rowCount();++row)if(table->item(row,0)&&QUuid(table->item(row,0)->data(Qt::UserRole).toString())==id){table->setCurrentCell(row,0);table->selectRow(row);break;}
            for(int tab=0;tab<workspaceTabs_->count();++tab)if(QUuid(workspaceTabs_->widget(tab)->property("profileId").toString())==profileId){workspaceTabs_->setCurrentIndex(tab);break;}
            if(chosen==edit)editSelectedServer();else removeSelectedServer();
        }
    });
    subscriptionToolbar->addWidget(addSubscriptionButton);subscriptionToolbar->addWidget(editSubscriptionButton);
    subscriptionToolbar->addWidget(refreshSubscriptionButton);subscriptionToolbar->addWidget(removeSubscriptionButton);subscriptionToolbar->addStretch();
    auto* subscriptionSearch=new QLineEdit(subscriptionsPage);subscriptionSearch->setClearButtonEnabled(true);subscriptionSearch->setMaximumWidth(320);subscriptionSearch->setPlaceholderText(QStringLiteral("Search subscription name, URL or status…"));
    subscriptionToolbar->addWidget(subscriptionSearch);subscriptionsLayout->addLayout(subscriptionToolbar);
    auto* subscriptionEmptyState=new QLabel(QStringLiteral("No subscriptions in this Profile. Add a subscription to keep its server list updated."),subscriptionsPage);
    subscriptionEmptyState->setObjectName(QStringLiteral("profileSubscriptionEmptyState"));subscriptionEmptyState->setWordWrap(true);subscriptionEmptyState->setAlignment(Qt::AlignCenter);subscriptionEmptyState->setMinimumHeight(92);subscriptionEmptyState->setStyleSheet(QStringLiteral("QLabel{padding:18px;color:palette(text);background:palette(alternate-base);border:1px dashed palette(mid);border-radius:8px;}"));
    subscriptionsLayout->addWidget(subscriptionEmptyState);subscriptionsLayout->addWidget(subs,1);
    connect(addSubscriptionButton,&QPushButton::clicked,this,[this]{addSubscription();});
    connect(editSubscriptionButton,&QPushButton::clicked,this,[this]{editSelectedSubscription();});
    connect(refreshSubscriptionButton,&QPushButton::clicked,this,[this]{refreshSubscriptions();});
    connect(removeSubscriptionButton,&QPushButton::clicked,this,[this]{removeSelectedSubscription();});
    connect(subscriptionSearch,&QLineEdit::textChanged,subs,[subs](const QString& query){applyTableFilter(subs,query);});
    tabs->addTab(serversPage,QStringLiteral("Servers"));tabs->addTab(subscriptionsPage,QStringLiteral("Subscriptions"));outer->addWidget(tabs);
    page->setProperty("profileId",profile.id.toString(QUuid::WithoutBraces));const QString key=profile.id.toString(QUuid::WithoutBraces);
    subs->setProperty("profileId",profile.id.toString(QUuid::WithoutBraces));profileTables_.insert(key,servers);profilePinnedLists_.insert(key,pinnedList);subscriptionTables_.insert(key,subs);profileServerEmptyStates_.insert(key,serverEmptyState);profileSubscriptionEmptyStates_.insert(key,subscriptionEmptyState);profileServerSearches_.insert(key,serverSearch);profileSubscriptionSearches_.insert(key,subscriptionSearch);
    workspaceTabs_->addTab(page,profile.name);refreshProfileServers(profile.id);refreshProfileSubscriptions(profile.id);refreshInstances();}
void MainWindow::addProfile(){
    if(!profileRepository_)return;
    bool ok=false;
    const QString name=QInputDialog::getText(this,QStringLiteral("New Profile"),QStringLiteral("Profile name:"),QLineEdit::Normal,{},&ok);
    if(!ok)return;
    Profile profile;profile.name=name;
    if(!profileRepository_->saveProfile(profile)){QMessageBox::warning(this,QStringLiteral("Cannot create Profile"),profileRepository_->lastError());return;}
    appendCoreDeckEvent(QStringLiteral("Profile '%1' created").arg(profile.name));
    addProfileTab(profile);
    refreshInstances();
    for(int tab=0;workspaceTabs_&&tab<workspaceTabs_->count();++tab){
        QWidget* page=workspaceTabs_->widget(tab);
        if(page&&QUuid(page->property("profileId").toString())==profile.id){workspaceTabs_->setCurrentIndex(tab);break;}
    }
}
void MainWindow::editSelectedProfile(){
    const QUuid id=activeProfileId();if(id.isNull()||!profileRepository_)return;
    const auto list=profileRepository_->profiles();const auto it=std::find_if(list.cbegin(),list.cend(),[&](const Profile& p){return p.id==id;});if(it==list.cend())return;
    bool ok=false;const QString name=QInputDialog::getText(this,QStringLiteral("Rename Profile"),QStringLiteral("Profile name:"),QLineEdit::Normal,it->name,&ok);if(!ok)return;
    Profile updated=*it;updated.name=name;if(!profileRepository_->saveProfile(updated)){QMessageBox::warning(this,QStringLiteral("Cannot rename Profile"),profileRepository_->lastError());return;}
    for(int i=10;i<workspaceTabs_->count();++i)if(QUuid(workspaceTabs_->widget(i)->property("profileId").toString())==id){workspaceTabs_->setTabText(i,updated.name);if(auto* title=findChild<QLabel*>(QStringLiteral("profileTitle_%1").arg(id.toString(QUuid::WithoutBraces))))title->setText(updated.name);break;}refreshInstances();
}

QUuid MainWindow::activeProfileId()const{if(!workspaceTabs_||workspaceTabs_->currentIndex()==0)return {};return QUuid(workspaceTabs_->currentWidget()->property("profileId").toString());}
void MainWindow::refreshProfileServers(const QUuid& id){
    invalidateSelectedProfileServersCache();
    if(!profileRepository_)return;const QString key=id.toString(QUuid::WithoutBraces);
    auto* t=profileTables_.value(key,nullptr);if(!t)return;const auto list=profileRepository_->servers(id);
    if(auto* empty=profileServerEmptyStates_.value(key,nullptr))empty->setVisible(list.isEmpty());
    t->setVisible(!list.isEmpty());
    t->setRowCount(list.size());
    if(auto* pinnedList=profilePinnedLists_.value(key,nullptr)){
        pinnedList->clear();
        for(const auto& server:list)if(server.pinned){
            auto* item=new QListWidgetItem(server.name+QStringLiteral("  ·  ")+server.protocol.toUpper(),pinnedList);
            item->setData(Qt::UserRole,server.id.toString(QUuid::WithoutBraces));
        }
        pinnedList->setVisible(!list.isEmpty());
    }
    for(qsizetype i=0;i<list.size();++i){const auto& x=list.at(i);const int r=static_cast<int>(i);
        const bool chain=x.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0;
        t->setItem(r,0,new QTableWidgetItem(x.name));t->setItem(r,1,new QTableWidgetItem(chain?QStringLiteral("CHAIN"):x.protocol.toUpper()));
        t->setItem(r,2,new QTableWidgetItem(chain?QStringLiteral("Multi-hop route"):x.address));t->setItem(r,3,new QTableWidgetItem(chain?QStringLiteral("—"):QString::number(x.port)));
        t->setItem(r,4,new QTableWidgetItem(x.enabled?QStringLiteral("Yes"):QStringLiteral("No")));
        t->setItem(r,5,new QTableWidgetItem(chain?QStringLiteral("—"):latencyResults_.value(x.id,QStringLiteral("Not tested"))));
        t->item(r,0)->setData(Qt::UserRole,x.id.toString(QUuid::WithoutBraces));
    }
    if(auto* search=profileServerSearches_.value(key,nullptr))applyTableFilter(t,search->text());
    int visibleRows=0;for(int row=0;row<t->rowCount();++row)if(!t->isRowHidden(row))++visibleRows;
    if(auto* empty=profileServerEmptyStates_.value(key,nullptr)){
        empty->setText(list.isEmpty()?QStringLiteral("No servers in this Profile yet. Use Add Server or Import Links to add your first connection."):QStringLiteral("No servers match the current search."));
        empty->setVisible(visibleRows==0);
    }
    t->setVisible(visibleRows>0);
    refreshInstances();
}
void MainWindow::refreshProfileSubscriptions(const QUuid& id){
    if(!profileRepository_)return;const QString key=id.toString(QUuid::WithoutBraces);
    auto* t=subscriptionTables_.value(key,nullptr);if(!t)return;const auto list=profileRepository_->subscriptions(id);
    if(auto* empty=profileSubscriptionEmptyStates_.value(key,nullptr))empty->setVisible(list.isEmpty());
    t->setVisible(!list.isEmpty());
    t->setRowCount(list.size());
    for(qsizetype i=0;i<list.size();++i){const auto& x=list.at(i);const int r=static_cast<int>(i);
        t->setItem(r,0,new QTableWidgetItem(x.name));t->setItem(r,1,new QTableWidgetItem(x.url));
        t->setItem(r,2,new QTableWidgetItem(x.enabled?QStringLiteral("Yes"):QStringLiteral("No")));
        t->setItem(r,3,new QTableWidgetItem(QString::number(x.updateIntervalMinutes)));t->setItem(r,4,new QTableWidgetItem(x.lastUpdatedUtc));
        t->item(r,0)->setData(Qt::UserRole,x.id.toString(QUuid::WithoutBraces));
    }
    if(auto* search=profileSubscriptionSearches_.value(key,nullptr))applyTableFilter(t,search->text());
    int visibleRows=0;for(int row=0;row<t->rowCount();++row)if(!t->isRowHidden(row))++visibleRows;
    if(auto* empty=profileSubscriptionEmptyStates_.value(key,nullptr)){
        empty->setText(list.isEmpty()?QStringLiteral("No subscriptions in this Profile. Add a subscription to keep its server list updated."):QStringLiteral("No subscriptions match the current search."));
        empty->setVisible(visibleRows==0);
    }
    t->setVisible(visibleRows>0);
    refreshInstances();
}
bool MainWindow::editServerDialog(Server& server,bool creating){
    QDialog dialog(this);dialog.setWindowTitle(creating?QStringLiteral("Add Server · Step 2 of 3"):QStringLiteral("Edit Server"));dialog.resize(760,780);
    auto* outer=new QVBoxLayout(&dialog);auto* scroll=new QScrollArea(&dialog);scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);
    auto* formPage=new QWidget(scroll);auto* form=new QFormLayout(formPage);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);scroll->setWidget(formPage);outer->addWidget(scroll,1);
    QLineEdit name(&dialog),address(&dialog);QComboBox protocol(&dialog);QSpinBox port(&dialog);
    protocol.addItems({QStringLiteral("vless"),QStringLiteral("vmess"),QStringLiteral("trojan"),QStringLiteral("shadowsocks"),QStringLiteral("socks"),QStringLiteral("http"),QStringLiteral("wireguard"),QStringLiteral("hysteria2"),QStringLiteral("tuic"),QStringLiteral("shadowtls"),QStringLiteral("ssh")});
    name.setText(server.name);address.setText(server.address);port.setRange(1,65535);port.setValue(server.port?server.port:443);protocol.setCurrentText(server.protocol.isEmpty()?QStringLiteral("vless"):server.protocol);
    form->addRow(QStringLiteral("Name"),&name);form->addRow(QStringLiteral("Protocol"),&protocol);form->addRow(QStringLiteral("Server address"),&address);form->addRow(QStringLiteral("Port"),&port);
    QJsonParseError jsonError;const auto initialDoc=QJsonDocument::fromJson(server.settingsJson.toUtf8(),&jsonError);const QJsonObject initial=jsonError.error==QJsonParseError::NoError&&initialDoc.isObject()?initialDoc.object():QJsonObject{};
    QHash<QString,QWidget*> fields;QHash<QString,QWidget*> labels;
    auto addText=[&](const QString& key,const QString& caption,const QString& fallback,bool secret=false){auto* edit=new QLineEdit(&dialog);edit->setText(initial.value(key).toString(fallback));if(secret)edit->setEchoMode(QLineEdit::Password);form->addRow(caption,edit);fields.insert(key,edit);labels.insert(key,form->labelForField(edit));return edit;};
    auto addChoice=[&](const QString& key,const QString& caption,const QStringList& choices,const QString& fallback){auto* combo=new QComboBox(&dialog);combo->addItems(choices);combo->setCurrentText(initial.value(key).toString(fallback));form->addRow(caption,combo);fields.insert(key,combo);labels.insert(key,form->labelForField(combo));return combo;};
    addText(QStringLiteral("user"),QStringLiteral("User ID / Username"),QString(),false);
    addText(QStringLiteral("id"),QStringLiteral("VMess UUID"),QString(),false);
    addText(QStringLiteral("password"),QStringLiteral("Password"),QString(),true);
    addText(QStringLiteral("flow"),QStringLiteral("VLESS flow"),QString());
    addChoice(QStringLiteral("net"),QStringLiteral("Transport"),{QStringLiteral("raw"),QStringLiteral("ws"),QStringLiteral("grpc"),QStringLiteral("xhttp"),QStringLiteral("httpupgrade")},QStringLiteral("raw"));
    addChoice(QStringLiteral("headerType"),QStringLiteral("Header type"),{QStringLiteral("none"),QStringLiteral("http")},QStringLiteral("none"));
    addChoice(QStringLiteral("security"),QStringLiteral("Transport security"),{QStringLiteral("none"),QStringLiteral("tls"),QStringLiteral("reality")},server.protocol==QStringLiteral("trojan")?QStringLiteral("tls"):QStringLiteral("none"));
    addText(QStringLiteral("sni"),QStringLiteral("SNI / Server name"),QString());
    addChoice(QStringLiteral("fp"),QStringLiteral("TLS fingerprint"),{QStringLiteral("chrome"),QStringLiteral("firefox"),QStringLiteral("safari"),QStringLiteral("edge"),QStringLiteral("randomized")},QStringLiteral("chrome"));
    addText(QStringLiteral("pbk"),QStringLiteral("Reality public key"),QString());
    addText(QStringLiteral("sid"),QStringLiteral("Reality short ID"),QString());
    addText(QStringLiteral("spx"),QStringLiteral("Reality spiderX"),QStringLiteral("/"));
    addText(QStringLiteral("path"),QStringLiteral("WebSocket path"),QStringLiteral("/"));
    addText(QStringLiteral("host"),QStringLiteral("Host header"),QString());
    addText(QStringLiteral("serviceName"),QStringLiteral("gRPC service name"),QString());
    addText(QStringLiteral("uuid"),QStringLiteral("TUIC UUID"),QString());
    addChoice(QStringLiteral("congestionControl"),QStringLiteral("TUIC congestion control"),{QStringLiteral("bbr"),QStringLiteral("cubic"),QStringLiteral("new_reno")},QStringLiteral("bbr"));
    addChoice(QStringLiteral("udpRelayMode"),QStringLiteral("TUIC UDP relay mode"),{QStringLiteral("native"),QStringLiteral("quic")},QStringLiteral("native"));
    auto* zeroRtt=new QCheckBox(QStringLiteral("Enable 0-RTT handshake"),&dialog);zeroRtt->setChecked(initial.value(QStringLiteral("zeroRtt")).toBool(false));form->addRow(QString(),zeroRtt);fields.insert(QStringLiteral("zeroRtt"),zeroRtt);labels.insert(QStringLiteral("zeroRtt"),form->labelForField(zeroRtt));
    addChoice(QStringLiteral("obfsType"),QStringLiteral("Hysteria2 obfuscation"),{QString(),QStringLiteral("salamander"),QStringLiteral("gecko")},QString());
    addText(QStringLiteral("obfsPassword"),QStringLiteral("Hysteria2 obfuscation password"),QString(),true);
    addText(QStringLiteral("upMbps"),QStringLiteral("Hysteria2 upload Mbps"),QString());
    addText(QStringLiteral("downMbps"),QStringLiteral("Hysteria2 download Mbps"),QString());
    addChoice(QStringLiteral("shadowtlsVersion"),QStringLiteral("ShadowTLS version"),{QStringLiteral("3"),QStringLiteral("2"),QStringLiteral("1")},QStringLiteral("3"));
    addText(QStringLiteral("shadowtlsPassword"),QStringLiteral("ShadowTLS password"),QString(),true);
    addChoice(QStringLiteral("innerMethod"),QStringLiteral("Inner Shadowsocks method"),{QStringLiteral("2022-blake3-aes-128-gcm"),QStringLiteral("aes-128-gcm"),QStringLiteral("chacha20-ietf-poly1305")},QStringLiteral("2022-blake3-aes-128-gcm"));
    addText(QStringLiteral("innerPassword"),QStringLiteral("Inner Shadowsocks password"),QString(),true);
    addText(QStringLiteral("sshUser"),QStringLiteral("SSH user"),QStringLiteral("root"));
    addText(QStringLiteral("sshPassword"),QStringLiteral("SSH password"),QString(),true);
    addText(QStringLiteral("sshPrivateKeyPath"),QStringLiteral("SSH private key path"),QString(),false);
    addText(QStringLiteral("sshHostKey"),QStringLiteral("SSH host key pin (optional)"),QString());
    addText(QStringLiteral("privateKey"),QStringLiteral("WireGuard private key (Base64)"),QString(),true);
    addText(QStringLiteral("peerPublicKey"),QStringLiteral("WireGuard peer public key (Base64)"),QString());
    addText(QStringLiteral("preSharedKey"),QStringLiteral("WireGuard pre-shared key (optional)"),QString(),true);
    addText(QStringLiteral("localAddress"),QStringLiteral("WireGuard local address/prefix (comma separated)"),QStringLiteral("10.0.0.2/32"));
    addText(QStringLiteral("allowedIPs"),QStringLiteral("WireGuard allowed IPs (comma separated)"),QStringLiteral("0.0.0.0/0, ::/0"));
    addText(QStringLiteral("keepalive"),QStringLiteral("WireGuard persistent keepalive (seconds)"),QStringLiteral("25"));
    addText(QStringLiteral("mtu"),QStringLiteral("WireGuard MTU"),QStringLiteral("1408"));
    addText(QStringLiteral("reserved"),QStringLiteral("WireGuard reserved bytes (optional, 0-255)"),QString());
    addText(QStringLiteral("aid"),QStringLiteral("Alter ID"),QStringLiteral("0"));
    addChoice(QStringLiteral("scy"),QStringLiteral("VMess encryption"),{QStringLiteral("auto"),QStringLiteral("aes-128-gcm"),QStringLiteral("chacha20-poly1305"),QStringLiteral("none")},QStringLiteral("auto"));
    addChoice(QStringLiteral("method"),QStringLiteral("Shadowsocks method"),{QStringLiteral("2022-blake3-aes-128-gcm"),QStringLiteral("2022-blake3-aes-256-gcm"),QStringLiteral("2022-blake3-chacha20-poly1305"),QStringLiteral("chacha20-ietf-poly1305"),QStringLiteral("aes-128-gcm"),QStringLiteral("aes-256-gcm")},QStringLiteral("chacha20-ietf-poly1305"));
    auto* insecure=new QCheckBox(QStringLiteral("Allow insecure TLS certificate"),&dialog);insecure->setChecked(initial.value(QStringLiteral("allowInsecure")).toBool(false));form->addRow(QString(),insecure);fields.insert(QStringLiteral("allowInsecure"),insecure);labels.insert(QStringLiteral("allowInsecure"),form->labelForField(insecure));
    const QHash<QString,QStringList> visible{
        {QStringLiteral("vless"),{QStringLiteral("user"),QStringLiteral("flow"),QStringLiteral("net"),QStringLiteral("headerType"),QStringLiteral("security"),QStringLiteral("sni"),QStringLiteral("fp"),QStringLiteral("pbk"),QStringLiteral("sid"),QStringLiteral("spx"),QStringLiteral("path"),QStringLiteral("host"),QStringLiteral("serviceName"),QStringLiteral("allowInsecure")}},
        {QStringLiteral("vmess"),{QStringLiteral("id"),QStringLiteral("aid"),QStringLiteral("scy"),QStringLiteral("net"),QStringLiteral("headerType"),QStringLiteral("security"),QStringLiteral("sni"),QStringLiteral("path"),QStringLiteral("host"),QStringLiteral("serviceName"),QStringLiteral("allowInsecure")}},
        {QStringLiteral("trojan"),{QStringLiteral("password"),QStringLiteral("net"),QStringLiteral("headerType"),QStringLiteral("security"),QStringLiteral("sni"),QStringLiteral("fp"),QStringLiteral("path"),QStringLiteral("host"),QStringLiteral("serviceName"),QStringLiteral("allowInsecure")}},
        {QStringLiteral("shadowsocks"),{QStringLiteral("method"),QStringLiteral("password")}},
        {QStringLiteral("socks"),{QStringLiteral("user"),QStringLiteral("password")}},
        {QStringLiteral("http"),{QStringLiteral("user"),QStringLiteral("password")}},
        {QStringLiteral("wireguard"),{QStringLiteral("privateKey"),QStringLiteral("peerPublicKey"),QStringLiteral("preSharedKey"),QStringLiteral("localAddress"),QStringLiteral("allowedIPs"),QStringLiteral("keepalive"),QStringLiteral("mtu"),QStringLiteral("reserved")}},
        {QStringLiteral("hysteria2"),{QStringLiteral("password"),QStringLiteral("sni"),QStringLiteral("fp"),QStringLiteral("allowInsecure"),QStringLiteral("obfsType"),QStringLiteral("obfsPassword"),QStringLiteral("upMbps"),QStringLiteral("downMbps")}},
        {QStringLiteral("tuic"),{QStringLiteral("uuid"),QStringLiteral("password"),QStringLiteral("congestionControl"),QStringLiteral("udpRelayMode"),QStringLiteral("zeroRtt"),QStringLiteral("sni"),QStringLiteral("fp"),QStringLiteral("allowInsecure")}},
        {QStringLiteral("shadowtls"),{QStringLiteral("shadowtlsVersion"),QStringLiteral("shadowtlsPassword"),QStringLiteral("innerMethod"),QStringLiteral("innerPassword"),QStringLiteral("sni"),QStringLiteral("fp"),QStringLiteral("allowInsecure")}},
        {QStringLiteral("ssh"),{QStringLiteral("sshUser"),QStringLiteral("sshPassword"),QStringLiteral("sshPrivateKeyPath"),QStringLiteral("sshHostKey")}}
    };
    auto updateFields=[&](const QString& selected){const QStringList active=visible.value(selected);for(auto it=fields.cbegin();it!=fields.cend();++it){const bool show=active.contains(it.key());it.value()->setVisible(show);if(labels.value(it.key()))labels.value(it.key())->setVisible(show);}};
    QObject::connect(&protocol,&QComboBox::currentTextChanged,&dialog,updateFields);updateFields(protocol.currentText());
    auto* note=new QLabel(QStringLiteral("VLESS, VMess, Trojan, Shadowsocks, SOCKS, HTTP and WireGuard are available with Xray. Hysteria2, TUIC, ShadowTLS and SSH require a sing-box Instance. Only settings for the selected protocol are shown."),&dialog);note->setWordWrap(true);note->setStyleSheet(QStringLiteral("color:palette(text);"));outer->addWidget(note);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);outer->addWidget(buttons);QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if(dialog.exec()!=QDialog::Accepted)return false;
    const QString selectedProtocol=protocol.currentText();const QString host=address.text().trimmed();const QString serverName=name.text().trimmed();
    if(host.isEmpty()||port.value()<1){QMessageBox::warning(this,QStringLiteral("Incomplete server"),QStringLiteral("Server address and port are required."));return false;}
    QJsonObject settings;const QStringList activeFields=visible.value(selectedProtocol);
    for(auto it=fields.cbegin();it!=fields.cend();++it){if(!activeFields.contains(it.key()))continue;if(auto* line=qobject_cast<QLineEdit*>(it.value())){if(!line->text().isEmpty())settings.insert(it.key(),line->text());}else if(auto* combo=qobject_cast<QComboBox*>(it.value()))settings.insert(it.key(),combo->currentText());else if(auto* check=qobject_cast<QCheckBox*>(it.value()))settings.insert(it.key(),check->isChecked());}
    if(selectedProtocol==QStringLiteral("vless")&&QUuid::fromString(settings.value(QStringLiteral("user")).toString()).isNull()){QMessageBox::warning(this,QStringLiteral("Invalid VLESS ID"),QStringLiteral("Enter a valid UUID for the VLESS user."));return false;}
    if(selectedProtocol==QStringLiteral("vmess")&&QUuid::fromString(settings.value(QStringLiteral("id")).toString()).isNull()){QMessageBox::warning(this,QStringLiteral("Invalid VMess ID"),QStringLiteral("Enter a valid UUID for the VMess user."));return false;}
    if(selectedProtocol==QStringLiteral("trojan")&&settings.value(QStringLiteral("password")).toString().isEmpty()){QMessageBox::warning(this,QStringLiteral("Missing password"),QStringLiteral("Trojan requires a password."));return false;}
    if(selectedProtocol==QStringLiteral("shadowsocks")&&settings.value(QStringLiteral("password")).toString().isEmpty()){QMessageBox::warning(this,QStringLiteral("Missing password"),QStringLiteral("Shadowsocks requires a password."));return false;}
    if(selectedProtocol==QStringLiteral("hysteria2")&&settings.value(QStringLiteral("password")).toString().isEmpty()){QMessageBox::warning(this,QStringLiteral("Missing password"),QStringLiteral("Hysteria2 requires a password."));return false;}
    if(selectedProtocol==QStringLiteral("hysteria2")&&!settings.value(QStringLiteral("obfsType")).toString().isEmpty()&&settings.value(QStringLiteral("obfsPassword")).toString().isEmpty()){QMessageBox::warning(this,QStringLiteral("Missing obfuscation password"),QStringLiteral("Hysteria2 obfuscation requires its own password."));return false;}
    if(selectedProtocol==QStringLiteral("tuic")&&(QUuid::fromString(settings.value(QStringLiteral("uuid")).toString()).isNull()||settings.value(QStringLiteral("password")).toString().isEmpty())){QMessageBox::warning(this,QStringLiteral("Incomplete TUIC credentials"),QStringLiteral("TUIC requires a valid UUID and password."));return false;}
    if(selectedProtocol==QStringLiteral("shadowtls")&&(settings.value(QStringLiteral("shadowtlsPassword")).toString().isEmpty()||settings.value(QStringLiteral("innerPassword")).toString().isEmpty())){QMessageBox::warning(this,QStringLiteral("Incomplete ShadowTLS credentials"),QStringLiteral("ShadowTLS requires its own password and the inner Shadowsocks password."));return false;}
    if(selectedProtocol==QStringLiteral("ssh")&&(settings.value(QStringLiteral("sshUser")).toString().isEmpty()||(settings.value(QStringLiteral("sshPassword")).toString().isEmpty()&&settings.value(QStringLiteral("sshPrivateKeyPath")).toString().isEmpty()))){QMessageBox::warning(this,QStringLiteral("Incomplete SSH credentials"),QStringLiteral("SSH requires a user and either a password or a private key path."));return false;}
    if(selectedProtocol==QStringLiteral("wireguard")&&(settings.value(QStringLiteral("privateKey")).toString().isEmpty()||settings.value(QStringLiteral("peerPublicKey")).toString().isEmpty()||settings.value(QStringLiteral("localAddress")).toString().isEmpty())){QMessageBox::warning(this,QStringLiteral("Incomplete WireGuard settings"),QStringLiteral("WireGuard requires a private key, peer public key and local interface address."));return false;}
    if(selectedProtocol==QStringLiteral("vless")&&settings.value(QStringLiteral("security")).toString()==QStringLiteral("reality")&&(settings.value(QStringLiteral("pbk")).toString().isEmpty()||settings.value(QStringLiteral("sni")).toString().isEmpty())){QMessageBox::warning(this,QStringLiteral("Incomplete Reality settings"),QStringLiteral("Reality requires both a public key and SNI."));return false;}
    server.name=serverName.isEmpty()?host+QLatin1Char(':')+QString::number(port.value()):serverName;server.protocol=selectedProtocol;server.address=host;server.port=static_cast<quint16>(port.value());server.settingsJson=QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));return true;
}
void MainWindow::addServer(){
    const QUuid profileId=activeProfileId();
    if(profileId.isNull()||!profileRepository_){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open a Profile workspace before adding a Server."));return;}
    QString profileName=QStringLiteral("Profile");
    for(const auto& profile:profileRepository_->profiles())if(profile.id==profileId){profileName=profile.name;break;}
    const int manualCount=static_cast<int>(profileRepository_->servers(profileId).size());
    QDialog picker(this);picker.setWindowTitle(QStringLiteral("Add server"));picker.setMinimumSize(900,720);picker.resize(960,780);
    auto* layout=new QVBoxLayout(&picker);layout->setContentsMargins(22,18,22,18);layout->setSpacing(10);
    auto* heading=new QHBoxLayout;
    auto* headingText=new QVBoxLayout;headingText->setSpacing(3);
    auto* title=new QLabel(QStringLiteral("Add server"),&picker);title->setStyleSheet(QStringLiteral("font-size:22px;font-weight:700;color:palette(window-text);"));
    auto* subtitle=new QLabel(QStringLiteral("to profile %1 · %2 manual servers").arg(profileName).arg(manualCount),&picker);
    subtitle->setStyleSheet(QStringLiteral("font-size:11px;color:palette(text);"));
    headingText->addWidget(title);headingText->addWidget(subtitle);heading->addLayout(headingText);heading->addStretch();
    auto* closeButton=new QPushButton(QStringLiteral("×"),&picker);closeButton->setFixedSize(34,34);closeButton->setToolTip(QStringLiteral("Close"));
    connect(closeButton,&QPushButton::clicked,&picker,&QDialog::reject);heading->addWidget(closeButton);layout->addLayout(heading);
    auto* steps=new QHBoxLayout;steps->setSpacing(10);
    auto addStep=[&](const QString& number,const QString& label,bool active){
        auto* item=new QHBoxLayout;auto* mark=new QLabel(number,&picker);mark->setFixedSize(24,24);mark->setAlignment(Qt::AlignCenter);
        mark->setStyleSheet(active?QStringLiteral("background:palette(highlight);color:palette(highlighted-text);border-radius:12px;font-weight:700;")
            :QStringLiteral("background:palette(alternate-base);color:palette(text);border:1px solid palette(mid);border-radius:12px;font-weight:700;"));
        auto* textLabel=new QLabel(label,&picker);textLabel->setStyleSheet(active?QStringLiteral("font-weight:700;color:palette(window-text);"):QStringLiteral("color:palette(text);"));
        item->addWidget(mark);item->addWidget(textLabel);steps->addLayout(item);
    };
    addStep(QStringLiteral("1"),QStringLiteral("Type"),true);steps->addWidget(new QLabel(QStringLiteral("────"),&picker));
    addStep(QStringLiteral("2"),QStringLiteral("Parameters"),false);steps->addWidget(new QLabel(QStringLiteral("────"),&picker));
    addStep(QStringLiteral("3"),QStringLiteral("Chain & review"),false);steps->addStretch();layout->addLayout(steps);
    struct ServerTypeOption{QString name;QString abbr;QString description;QString value;QString core;};
    const QList<QPair<QString,QList<ServerTypeOption>>> groups{
        {QStringLiteral("STANDARD  ·  Xray & sing-box"),{
            {QStringLiteral("VLESS"),QStringLiteral("VL"),QStringLiteral("Lightweight; supports REALITY and XTLS Vision"),QStringLiteral("vless"),QStringLiteral("BOTH")},
            {QStringLiteral("VMess"),QStringLiteral("VM"),QStringLiteral("Classic V2Ray protocol with built-in encryption"),QStringLiteral("vmess"),QStringLiteral("BOTH")},
            {QStringLiteral("Trojan"),QStringLiteral("TJ"),QStringLiteral("Password auth that looks like normal HTTPS"),QStringLiteral("trojan"),QStringLiteral("BOTH")},
            {QStringLiteral("Shadowsocks"),QStringLiteral("SS"),QStringLiteral("AEAD and 2022 ciphers, simple and fast"),QStringLiteral("shadowsocks"),QStringLiteral("BOTH")},
            {QStringLiteral("SOCKS"),QStringLiteral("S5"),QStringLiteral("Upstream SOCKS5 proxy, often a chain hop"),QStringLiteral("socks"),QStringLiteral("BOTH")},
            {QStringLiteral("HTTP"),QStringLiteral("HT"),QStringLiteral("Upstream HTTP / HTTPS proxy"),QStringLiteral("http"),QStringLiteral("BOTH")},
            {QStringLiteral("WireGuard"),QStringLiteral("WG"),QStringLiteral("WireGuard tunnel used as an outbound"),QStringLiteral("wireguard"),QStringLiteral("BOTH")}
        }},
        {QStringLiteral("QUIC & TUNNELS  ·  requires sing-box"),{
            {QStringLiteral("Hysteria2"),QStringLiteral("H2"),QStringLiteral("QUIC-based, fast on lossy links, port hopping"),QStringLiteral("hysteria2"),QStringLiteral("SING-BOX")},
            {QStringLiteral("TUIC"),QStringLiteral("TU"),QStringLiteral("QUIC-based v5 with UUID + password"),QStringLiteral("tuic"),QStringLiteral("SING-BOX")},
            {QStringLiteral("ShadowTLS"),QStringLiteral("ST"),QStringLiteral("Hides Shadowsocks behind a real TLS handshake"),QStringLiteral("shadowtls"),QStringLiteral("SING-BOX")},
            {QStringLiteral("SSH"),QStringLiteral("SH"),QStringLiteral("Tunnel through an SSH server"),QStringLiteral("ssh"),QStringLiteral("SING-BOX")}
        }},
        {QStringLiteral("SPECIAL"),{
            {QStringLiteral("Chain"),QStringLiteral("⇢"),QStringLiteral("Join existing servers into one multi-hop route"),QStringLiteral("chain"),QStringLiteral("BOTH")},
            {QStringLiteral("Import"),QStringLiteral("⧉"),QStringLiteral("Paste share links, subscription content, or scan a QR code"),QStringLiteral("import"),QStringLiteral("BOTH")}
        }}
    };
    QString selectedProtocol=QStringLiteral("vless");QList<QPushButton*> cards;
    for(const auto& group:groups){
        auto* groupTitle=new QLabel(group.first,&picker);
        groupTitle->setStyleSheet(QStringLiteral("font-size:10px;font-weight:700;letter-spacing:1px;color:palette(text);padding-top:6px;"));
        layout->addWidget(groupTitle);
        auto* grid=new QGridLayout;grid->setHorizontalSpacing(10);grid->setVerticalSpacing(9);
        for(int i=0;i<group.second.size();++i){
            const auto option=group.second.at(i);
            auto* card=new QPushButton(&picker);card->setCheckable(true);card->setMinimumSize(190,86);card->setProperty("serverType",option.value);card->setAccessibleName(option.name+QStringLiteral(" · ")+option.description);
            card->setStyleSheet(QStringLiteral(
                "QPushButton{background:palette(alternate-base);border:1px solid palette(mid);border-radius:9px;text-align:left;padding:8px;}"
                "QPushButton:checked{background:palette(button);border:2px solid palette(highlight);}"
            ));
            auto* cardLayout=new QVBoxLayout(card);cardLayout->setContentsMargins(0,0,0,0);cardLayout->setSpacing(5);
            auto* top=new QHBoxLayout;auto* abbreviation=new QLabel(option.abbr,card);abbreviation->setFixedSize(30,30);abbreviation->setAlignment(Qt::AlignCenter);
            abbreviation->setStyleSheet(QStringLiteral("background:palette(button);color:palette(highlight);border-radius:7px;font-size:10px;font-weight:800;"));
            auto* name=new QLabel(option.name,card);name->setStyleSheet(QStringLiteral("font-size:12px;font-weight:700;color:palette(window-text);"));
            auto* core=new QLabel(option.core,card);core->setStyleSheet(option.core==QStringLiteral("SING-BOX")?QStringLiteral("font-size:8px;font-weight:800;color:#D5A85A;"):QStringLiteral("font-size:8px;font-weight:800;color:palette(text);"));
            top->addWidget(abbreviation);top->addWidget(name);top->addStretch();top->addWidget(core);
            auto* description=new QLabel(option.description,card);description->setWordWrap(true);
            description->setStyleSheet(QStringLiteral("font-size:10px;color:palette(text);background:transparent;"));
            cardLayout->addLayout(top);cardLayout->addWidget(description);
            cards.append(card);grid->addWidget(card,i/4,i%4);
            connect(card,&QPushButton::clicked,&picker,[&selectedProtocol,&cards,card,option]{
                selectedProtocol=option.value;for(auto* other:cards)other->setChecked(other==card);
            });
        }
        layout->addLayout(grid);
    }
    for(auto* card:cards)if(card->property("serverType").toString()==QStringLiteral("vless"))card->setChecked(true);
    // The first option is VLESS; keep its card selected by identity.
    if(!cards.isEmpty())cards.first()->setChecked(true);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Cancel|QDialogButtonBox::Ok,&picker);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Next →"));
    layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::accepted,&picker,&QDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,&picker,&QDialog::reject);
    if(picker.exec()!=QDialog::Accepted)return;
    addServer(selectedProtocol);
}
void MainWindow::addServer(const QString& protocol){
    if(protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0){buildChain();return;}
    if(protocol.compare(QStringLiteral("import"),Qt::CaseInsensitive)==0){importServerLinks();return;}
    const QUuid pid=activeProfileId();if(pid.isNull()||!profileRepository_){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open a Profile tab first."));return;}
    Server server;server.profileId=pid;server.protocol=protocol;
    server.port=protocol==QStringLiteral("socks")?1080:protocol==QStringLiteral("http")?8080:protocol==QStringLiteral("shadowsocks")?8388:protocol==QStringLiteral("wireguard")?51820:protocol==QStringLiteral("ssh")?22:443;
    for(;;){
        if(!editServerDialog(server,true))return;
        QDialog review(this);review.setWindowTitle(QStringLiteral("Add Server · Step 3 of 3"));review.setMinimumSize(520,360);
        auto* reviewLayout=new QVBoxLayout(&review);reviewLayout->setContentsMargins(22,20,22,18);reviewLayout->setSpacing(12);
        auto* step=new QLabel(QStringLiteral("STEP 3 OF 3  ·  REVIEW & SAVE"),&review);
        step->setStyleSheet(QStringLiteral("font-size:10px;font-weight:700;color:palette(link);"));
        auto* heading=new QLabel(QStringLiteral("Review server details"),&review);
        heading->setStyleSheet(QStringLiteral("font-size:21px;font-weight:700;color:palette(window-text);"));
        reviewLayout->addWidget(step);reviewLayout->addWidget(heading);
        auto* summary=new QFrame(&review);summary->setObjectName(QStringLiteral("summaryCard"));
        auto* summaryLayout=new QFormLayout(summary);summaryLayout->setContentsMargins(14,12,14,12);summaryLayout->setSpacing(10);
        summaryLayout->addRow(QStringLiteral("Name"),new QLabel(server.name,summary));
        summaryLayout->addRow(QStringLiteral("Protocol"),new QLabel(server.protocol.toUpper(),summary));
        summaryLayout->addRow(QStringLiteral("Address"),new QLabel(server.address,summary));
        summaryLayout->addRow(QStringLiteral("Port"),new QLabel(QString::number(server.port),summary));
        reviewLayout->addWidget(summary,1);
        auto* actions=new QHBoxLayout;actions->addStretch();
        auto* back=new QPushButton(QStringLiteral("Back to details"),&review);
        auto* cancel=new QPushButton(QStringLiteral("Cancel"),&review);
        auto* save=new QPushButton(QStringLiteral("Save server"),&review);save->setObjectName(QStringLiteral("primaryButton"));
        actions->addWidget(back);actions->addWidget(cancel);actions->addWidget(save);reviewLayout->addLayout(actions);
        bool returnToDetails=false;
        connect(back,&QPushButton::clicked,&review,[&review,&returnToDetails]{returnToDetails=true;review.reject();});
        connect(cancel,&QPushButton::clicked,&review,&QDialog::reject);
        connect(save,&QPushButton::clicked,&review,&QDialog::accept);
        if(review.exec()==QDialog::Accepted)break;
        if(!returnToDetails)return;
    }
    if(!profileRepository_->saveServer(server)){QMessageBox::warning(this,QStringLiteral("Cannot save Server"),profileRepository_->lastError());return;}
    appendCoreDeckEvent(QStringLiteral("Server '%1' added to Profile %2").arg(server.name).arg(pid.toString(QUuid::WithoutBraces)));
    refreshProfileServers(pid);refreshInstances();
}
void MainWindow::copySelectedServer(){
    const QUuid pid=activeProfileId();if(pid.isNull()||!profileRepository_)return;auto* table=profileTables_.value(pid.toString(QUuid::WithoutBraces),nullptr);if(!table)return;
    QSet<int> rows;for(const auto* item:table->selectedItems())rows.insert(item->row());if(rows.isEmpty()&&table->currentRow()>=0)rows.insert(table->currentRow());
    const auto servers=profileRepository_->servers(pid);QJsonArray array;
    QList<int> orderedRows=rows.values();std::sort(orderedRows.begin(),orderedRows.end());
    for(const int row:orderedRows){const auto* cell=table->item(row,0);if(!cell)continue;const QUuid id(cell->data(Qt::UserRole).toString());const auto it=std::find_if(servers.cbegin(),servers.cend(),[&](const Server& s){return s.id==id;});if(it==servers.cend())continue;
        QJsonObject object{{QStringLiteral("name"),it->name},{QStringLiteral("protocol"),it->protocol},{QStringLiteral("sourceProfileId"),pid.toString(QUuid::WithoutBraces)},{QStringLiteral("address"),it->address},{QStringLiteral("port"),static_cast<int>(it->port)},{QStringLiteral("settings"),QJsonDocument::fromJson(it->settingsJson.toUtf8()).object()}};
        array.append(object);
    }
    if(array.isEmpty())return;QApplication::clipboard()->setText(QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact)));
    statusBar()->showMessage(QStringLiteral("Copied %1 server(s). Select another Profile and paste.").arg(array.size()),5000);
}
void MainWindow::pasteServers(){
    const QUuid profileId=activeProfileId();
    if(profileId.isNull()||!profileRepository_)return;
    const QString clipboard=QApplication::clipboard()->text().trimmed();
    if(clipboard.isEmpty())return;
    QJsonParseError jsonError;
    const auto document=QJsonDocument::fromJson(clipboard.toUtf8(),&jsonError);
    QList<Server> imported;
    QStringList failures;
    if(jsonError.error==QJsonParseError::NoError&&document.isArray()){
        const auto available=profileRepository_->servers(profileId);
        for(const auto& value:document.array()){
            if(!value.isObject()){failures.append(QStringLiteral("Skipped a malformed copied server entry."));continue;}
            const auto object=value.toObject();
            Server server;server.profileId=profileId;server.name=object.value(QStringLiteral("name")).toString().trimmed();
            server.protocol=object.value(QStringLiteral("protocol")).toString().trimmed().toLower();
            server.address=object.value(QStringLiteral("address")).toString().trimmed();
            const int port=object.value(QStringLiteral("port")).toInt();
            const QUuid sourceProfileId(object.value(QStringLiteral("sourceProfileId")).toString());
            const auto settingsValue=object.value(QStringLiteral("settings"));
            if(port<1||port>65535||server.name.isEmpty()||server.protocol.isEmpty()||server.address.isEmpty()||!settingsValue.isObject()){
                failures.append(QStringLiteral("Skipped an invalid copied server entry."));continue;
            }
            server.port=static_cast<quint16>(port);
            server.settingsJson=QString::fromUtf8(QJsonDocument(settingsValue.toObject()).toJson(QJsonDocument::Compact));
            server.id=QUuid::createUuid();
            if(server.protocol==QStringLiteral("chain")){
                if(sourceProfileId!=profileId){failures.append(server.name+QStringLiteral(": Chains can only be pasted into their source Profile; use Export Proxy Chain to move them with their dependencies."));continue;}
                const auto resolution=resolveChainServers(available,server);
                if(!resolution.ok()){failures.append(server.name+QStringLiteral(": ")+resolution.error);continue;}
                server.name+=QStringLiteral(" Copy");
            }else{
                const auto dialerValue=settingsValue.toObject().value(QStringLiteral("dialerServerIds"));
                if(!dialerValue.isUndefined()){
                    if(!dialerValue.isArray()){
                        failures.append(server.name+QStringLiteral(": invalid dial-through definition."));continue;
                    }
                    if(!dialerValue.toArray().isEmpty()&&sourceProfileId!=profileId){
                        failures.append(server.name+QStringLiteral(": this Server depends on dial-through Hops in another Profile. Export the entire Profile to preserve its dependencies."));continue;
                    }
                    if(!dialerValue.toArray().isEmpty()){
                        QList<Server> validationServers=available;validationServers.append(server);
                        const auto resolution=resolveChainServers(validationServers,server);
                        if(!resolution.ok()){failures.append(server.name+QStringLiteral(": ")+resolution.error);continue;}
                    }
                }
            }
            imported.append(server);
        }
    }else{
        ShareLinkParser parser;
        const auto results=parser.parseMany(clipboard,profileId);
        for(qsizetype i=0;i<results.size();++i){
            if(!results.at(i).server){failures.append(QStringLiteral("Line %1: %2").arg(i+1).arg(results.at(i).error));continue;}
            imported.append(*results.at(i).server);
        }
    }
    int copied=0;
    for(auto server:imported){
        server.profileId=profileId;server.subscriptionId={};
        if(!profileRepository_->saveServer(server))failures.append(server.name+QStringLiteral(": ")+profileRepository_->lastError());
        else ++copied;
    }
    refreshProfileServers(profileId);
    QString summary=QStringLiteral("Added %1 server(s) to this Profile.").arg(copied);
    if(!failures.isEmpty())summary+=QStringLiteral("\n\n")+failures.join(QLatin1Char('\n'));
    QMessageBox::information(this,QStringLiteral("Paste servers"),summary);
}

void MainWindow::editSelectedServer(){
    const QUuid pid=activeProfileId();if(pid.isNull()||!profileRepository_)return;auto* table=profileTables_.value(pid.toString(QUuid::WithoutBraces),nullptr);if(!table||table->currentRow()<0)return;
    const QUuid id(table->item(table->currentRow(),0)->data(Qt::UserRole).toString());const auto servers=profileRepository_->servers(pid);const auto it=std::find_if(servers.cbegin(),servers.cend(),[&](const Server& server){return server.id==id;});if(it==servers.cend())return;
    if(it->protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0){buildChain(it->id);return;}
    if(!it->subscriptionId.isNull()){QMessageBox::information(this,QStringLiteral("Subscription-managed server"),QStringLiteral("Edit the source subscription instead. This server will be replaced on the next refresh."));return;}
    Server updated=*it;if(!editServerDialog(updated,false))return;if(!profileRepository_->saveServer(updated)){QMessageBox::warning(this,QStringLiteral("Cannot update Server"),profileRepository_->lastError());return;}refreshProfileServers(pid);
}

void MainWindow::importServerLinks(){const QUuid pid=activeProfileId();if(pid.isNull()||!profileRepository_){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open a Profile tab first."));return;}bool ok=false;const QString text=QInputDialog::getMultiLineText(this,QStringLiteral("Import share links"),QStringLiteral("Paste supported VLESS, VMess, Trojan, Shadowsocks, SOCKS, HTTP, Hysteria2 (hy2), TUIC, AnyTLS, or NaiveProxy links (one per line):"),QApplication::clipboard()->text(),&ok);if(!ok||text.trimmed().isEmpty())return;ShareLinkParser parser;const auto results=parser.parseMany(text,pid);int count=0;QStringList errors;for(qsizetype i=0;i<results.size();++i){const auto& x=results.at(i);if(!x.server){errors.append(QStringLiteral("Line %1: %2").arg(i+1).arg(x.error));continue;}Server server=*x.server;const QByteArray key=(server.protocol+QLatin1Char('|')+server.address+QLatin1Char('|')+QString::number(server.port)+QLatin1Char('|')+server.settingsJson).toUtf8();server.id=QUuid::createUuidV5(pid,key);if(!profileRepository_->saveServer(server)){errors.append(QStringLiteral("Line %1: %2").arg(i+1).arg(profileRepository_->lastError()));continue;}++count;}refreshProfileServers(pid);QString summary=QStringLiteral("Imported %1 server(s).").arg(count);if(!errors.isEmpty())summary+=QStringLiteral("\n\n")+errors.join(QLatin1Char('\n'));QMessageBox::information(this,QStringLiteral("Import results"),summary);}
void MainWindow::exportProxyChain(const QUuid& profileId,const QUuid& chainId){
    if(!profileRepository_||profileId.isNull()||chainId.isNull())return;
    const auto archive=profileRepository_->exportChain(profileId,chainId);
    if(!archive.isObject()){QMessageBox::warning(this,QStringLiteral("Export Proxy Chain"),profileRepository_->lastError());return;}
    QString chainName=QStringLiteral("proxy-chain");
    for(const auto& server:profileRepository_->servers(profileId))if(server.id==chainId){chainName=server.name;break;}
    QString safeName=chainName;for(qsizetype i=0;i<safeName.size();++i){const QChar character=safeName.at(i);if(!character.isLetterOrNumber()&&character!=QLatin1Char('-')&&character!=QLatin1Char('_'))safeName[i]=QLatin1Char('-');}
    const QString path=QFileDialog::getSaveFileName(this,QStringLiteral("Export Proxy Chain"),safeName+QStringLiteral(".coredeck-chain.json"),QStringLiteral("CoreDeck Proxy Chain (*.coredeck-chain.json);;JSON files (*.json)"));
    if(path.isEmpty())return;
    const QByteArray payload=archive.toJson(QJsonDocument::Indented);
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly)){
        QMessageBox::warning(this,QStringLiteral("Export Proxy Chain"),file.errorString());return;
    }
    if(file.write(payload)!=payload.size()||!file.commit()){
        const QString error=file.errorString();file.cancelWriting();
        QMessageBox::warning(this,QStringLiteral("Export Proxy Chain"),error);return;
    }
    statusBar()->showMessage(QStringLiteral("Proxy Chain '%1' and its %2 Hop dependencies were exported.").arg(chainName).arg(archive.object().value(QStringLiteral("hops")).toArray().size()),7000);
}
void MainWindow::exportProxyChainFromUi(const QString& profileValue, const QString& chainValue) {
    exportProxyChain(QUuid(profileValue), QUuid(chainValue));
}
void MainWindow::importProxyChainFromUi() { emit uiDataChanged(); }
bool MainWindow::importProxyChainFromFile(const QString& urlOrPath) {
    const QUuid profileId = qmlSelectedProfileId_;
    if (profileId.isNull() || !profileRepository_) {
        proxyChainStatus_ = QStringLiteral("Open the destination Profile before importing a Proxy Chain.");
        emit uiDataChanged(); return false;
    }
    const QUrl url(urlOrPath);
    const QString path = url.isLocalFile() ? url.toLocalFile() : urlOrPath;
    QFileInfo info(path);
    if (!info.exists() || !info.isFile() || info.size() > 4 * 1024 * 1024) {
        proxyChainStatus_ = QStringLiteral("Select a readable Proxy Chain archive smaller than 4 MiB.");
        emit uiDataChanged(); return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        proxyChainStatus_ = file.errorString(); emit uiDataChanged(); return false;
    }
    const QByteArray payload = file.readAll();
    QJsonParseError parseError;
    const auto archive = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !archive.isObject()) {
        proxyChainStatus_ = QStringLiteral("Invalid Proxy Chain JSON: ") + parseError.errorString();
        emit uiDataChanged(); return false;
    }
    QUuid importedId;
    if (!profileRepository_->importChain(profileId, archive, &importedId)) {
        proxyChainStatus_ = profileRepository_->lastError(); emit uiDataChanged(); return false;
    }
    refreshProfileServers(profileId);
    proxyChainStatus_ = QStringLiteral("Proxy Chain imported with all required Hop dependencies.");
    emit uiDataChanged();
    return true;
}
bool MainWindow::exportProxyChainToFile(const QString& profileValue, const QString& chainValue, const QString& urlOrPath) {
    if (QMessageBox::warning(this, QStringLiteral("Export Proxy Chain"), QStringLiteral("This archive contains server credentials and keys for every Hop. Store it securely. Continue?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return false;
    const QUuid profileId(profileValue), chainId(chainValue);
    if (!profileRepository_ || profileId.isNull() || chainId.isNull()) return false;
    const QUrl url(urlOrPath);
    const QString path = url.isLocalFile() ? url.toLocalFile() : urlOrPath;
    if (path.isEmpty()) return false;
    const auto archive = profileRepository_->exportChain(profileId, chainId);
    if (!archive.isObject()) { proxyChainStatus_ = profileRepository_->lastError(); emit uiDataChanged(); return false; }
    QString chainName = QStringLiteral("proxy-chain");
    for (const auto& server : profileRepository_->servers(profileId)) if (server.id == chainId) { chainName = server.name; break; }
    const QByteArray payload = archive.toJson(QJsonDocument::Indented);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(payload) != payload.size() || !file.commit()) {
        proxyChainStatus_ = file.errorString(); file.cancelWriting(); emit uiDataChanged(); return false;
    }
    proxyChainStatus_ = QStringLiteral("Exported '%1' with %2 Hop dependencies.").arg(chainName).arg(archive.object().value(QStringLiteral("hops")).toArray().size());
    emit uiDataChanged();
    return true;
}
bool MainWindow::exportProfileToFile(const QString& profileValue,const QString& urlOrPath) {
    if(QMessageBox::warning(this,QStringLiteral("Export Profile"),QStringLiteral("This archive contains server credentials, passwords and private keys. Store it securely. Continue?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return false;
    const QUuid profileId(profileValue);
    if(!profileRepository_||profileId.isNull())return false;
    const QUrl url(urlOrPath);
    const QString path=url.isLocalFile()?url.toLocalFile():urlOrPath;
    if(path.trimmed().isEmpty())return false;
    const QJsonDocument archive=profileRepository_->exportProfile(profileId);
    if(!archive.isObject()){
        QMessageBox::warning(this,QStringLiteral("Export Profile"),profileRepository_->lastError());return false;
    }
    QSaveFile file(path);
    const QByteArray payload=archive.toJson(QJsonDocument::Indented);
    if(!file.open(QIODevice::WriteOnly)||file.write(payload)!=payload.size()||!file.commit()){
        const QString error=file.errorString();file.cancelWriting();
        QMessageBox::warning(this,QStringLiteral("Export Profile"),error);return false;
    }
    QString profileName=QStringLiteral("Profile");
    for(const auto& profile:profileRepository_->profiles())if(profile.id==profileId){profileName=profile.name;break;}
    statusBar()->showMessage(QStringLiteral("Exported Profile '%1'. Subscription sources are omitted; their server entries are included as manual servers.").arg(profileName),8000);
    return true;
}
bool MainWindow::importProfileFromFile(const QString& urlOrPath) {
    if(!profileRepository_)return false;
    const QUrl url(urlOrPath);
    const QString path=url.isLocalFile()?url.toLocalFile():urlOrPath;
    const QFileInfo info(path);
    if(!info.exists()||!info.isFile()||info.size()>16*1024*1024){
        QMessageBox::warning(this,QStringLiteral("Import Profile"),QStringLiteral("Select a readable Profile archive smaller than 16 MiB."));return false;
    }
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)){
        QMessageBox::warning(this,QStringLiteral("Import Profile"),file.errorString());return false;
    }
    const QByteArray payload=file.readAll();
    QJsonParseError parseError;
    const QJsonDocument archive=QJsonDocument::fromJson(payload,&parseError);
    if(parseError.error!=QJsonParseError::NoError||!archive.isObject()){
        QMessageBox::warning(this,QStringLiteral("Import Profile"),QStringLiteral("Invalid Profile JSON: %1").arg(parseError.errorString()));return false;
    }
    Profile imported;
    if(!profileRepository_->importProfile(archive,&imported)){
        QMessageBox::warning(this,QStringLiteral("Import Profile"),profileRepository_->lastError());return false;
    }
    openProfileFromUi(imported.id.toString(QUuid::WithoutBraces));
    QMessageBox::information(this,QStringLiteral("Profile imported"),QStringLiteral("Profile '%1' was imported. Subscription URLs and update schedules are not included; their server entries were imported as manual servers.").arg(imported.name));
    statusBar()->showMessage(QStringLiteral("Imported Profile '%1' with its Servers and Proxy Chain dependencies.").arg(imported.name),7000);
    return true;
}
void MainWindow::importProxyChain(){
    const QUuid profileId=activeProfileId();
    if(profileId.isNull()||!profileRepository_){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open the destination Profile before importing a Proxy Chain."));return;}
    const QString path=QFileDialog::getOpenFileName(this,QStringLiteral("Import Proxy Chain"),QString(),QStringLiteral("CoreDeck Proxy Chain (*.coredeck-chain.json *.json);;All files (*)"));
    if(path.isEmpty())return;
    QFile file(path);
    if(QFileInfo(path).size()>4*1024*1024){QMessageBox::warning(this,QStringLiteral("Import Proxy Chain"),QStringLiteral("Proxy Chain archives must be smaller than 4 MiB."));return;}
    if(!file.open(QIODevice::ReadOnly)){QMessageBox::warning(this,QStringLiteral("Import Proxy Chain"),file.errorString());return;}
    const QByteArray payload=file.readAll();file.close();
    QJsonParseError parseError;const auto archive=QJsonDocument::fromJson(payload,&parseError);
    if(parseError.error!=QJsonParseError::NoError||!archive.isObject()){
        QMessageBox::warning(this,QStringLiteral("Import Proxy Chain"),QStringLiteral("The selected file is not a valid JSON Proxy Chain archive: %1").arg(parseError.errorString()));return;
    }
    QUuid importedId;
    if(!profileRepository_->importChain(profileId,archive,&importedId)){
        QMessageBox::warning(this,QStringLiteral("Import Proxy Chain"),profileRepository_->lastError());return;
    }
    refreshProfileServers(profileId);
    statusBar()->showMessage(QStringLiteral("Proxy Chain imported with its required Hop dependencies."),7000);
    if(auto* table=profileTables_.value(profileId.toString(QUuid::WithoutBraces),nullptr)){
        for(int row=0;row<table->rowCount();++row)if(table->item(row,0)&&QUuid(table->item(row,0)->data(Qt::UserRole).toString())==importedId){table->setCurrentCell(row,0);table->selectRow(row);break;}
    }
}

void MainWindow::removeSelectedServer(){
    const QUuid pid=activeProfileId();if(pid.isNull()||!profileRepository_)return;auto* table=profileTables_.value(pid.toString(QUuid::WithoutBraces),nullptr);if(!table)return;
    QSet<int> rows;for(const auto* item:table->selectedItems())rows.insert(item->row());if(rows.isEmpty()&&table->currentRow()>=0)rows.insert(table->currentRow());if(rows.isEmpty())return;
    QList<QUuid> ids;for(const int row:rows){const auto* item=table->item(row,0);if(item)ids.append(QUuid(item->data(Qt::UserRole).toString()));}
    QSet<QUuid> selectedIds;for(const auto& selectedId:ids)selectedIds.insert(selectedId);
    for(const auto& instance:registry_.all())if(instance.profileId==pid&&(selectedIds.contains(instance.serverId)||std::any_of(instance.chainServerIds.cbegin(),instance.chainServerIds.cend(),[&](const QUuid& hop){return selectedIds.contains(hop);}))){
        QMessageBox::warning(this,QStringLiteral("Server assigned to an Instance"),QStringLiteral("Reassign Instance '%1' before deleting its selected Server or Chain hop.").arg(instance.name));return;
    }
    QStringList dependentChains;
    for(const auto& chain:profileRepository_->servers(pid))if(chain.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0&&!selectedIds.contains(chain.id)){
        const auto definition=QJsonDocument::fromJson(chain.settingsJson.toUtf8()).object();
        for(const auto& hop:definition.value(QStringLiteral("serverIds")).toArray())if(selectedIds.contains(QUuid(hop.toString()))){dependentChains.append(chain.name);break;}
    }
    if(!dependentChains.isEmpty()){QMessageBox::warning(this,QStringLiteral("Server is used by a Proxy Chain"),QStringLiteral("Remove or edit these Chains before deleting their hop servers: %1").arg(dependentChains.join(QStringLiteral(", "))));return;}
    QSettings confirmations;if(confirmations.value(QStringLiteral("general/confirmDestructive"),true).toBool()&&QMessageBox::question(this,QStringLiteral("Remove servers"),QStringLiteral("Remove %1 selected server(s)? Instances using these servers will need a new selection.").arg(ids.size()),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    if(!profileRepository_->removeServers(ids)){QMessageBox::warning(this,QStringLiteral("Cannot remove Servers"),profileRepository_->lastError());return;}
    refreshProfileServers(pid);statusBar()->showMessage(QStringLiteral("Removed %1 server(s) atomically.").arg(ids.size()),5000);
}
void MainWindow::addSubscription(){const QUuid pid=activeProfileId();if(pid.isNull()||!profileRepository_){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open a Profile tab first."));return;}QDialog d(this);d.setWindowTitle(QStringLiteral("Add Subscription"));QFormLayout f(&d);QLineEdit name(&d),url(&d);QSpinBox interval(&d);QCheckBox enabled(&d);interval.setRange(5,10080);interval.setValue(360);enabled.setChecked(true);f.addRow(QStringLiteral("Name"),&name);f.addRow(QStringLiteral("HTTP(S) URL"),&url);f.addRow(QStringLiteral("Update interval (minutes)"),&interval);f.addRow(QStringLiteral("Enabled"),&enabled);QDialogButtonBox b(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&d);f.addRow(&b);connect(&b,&QDialogButtonBox::accepted,&d,&QDialog::accept);connect(&b,&QDialogButtonBox::rejected,&d,&QDialog::reject);if(d.exec()!=QDialog::Accepted)return;Subscription x;x.profileId=pid;x.name=name.text();x.url=url.text();x.updateIntervalMinutes=interval.value();x.enabled=enabled.isChecked();if(!profileRepository_->saveSubscription(x)){QMessageBox::warning(this,QStringLiteral("Cannot save Subscription"),profileRepository_->lastError());return;}refreshProfileSubscriptions(pid);}
void MainWindow::editSelectedSubscription(){
    const QUuid pid=activeProfileId();if(pid.isNull()||!profileRepository_)return;
    auto* table=subscriptionTables_.value(pid.toString(QUuid::WithoutBraces),nullptr);if(!table||table->currentRow()<0)return;
    const QUuid id(table->item(table->currentRow(),0)->data(Qt::UserRole).toString());const auto list=profileRepository_->subscriptions(pid);
    const auto it=std::find_if(list.cbegin(),list.cend(),[&](const Subscription& sub){return sub.id==id;});if(it==list.cend())return;
    QDialog dialog(this);dialog.setWindowTitle(QStringLiteral("Edit Subscription"));QFormLayout form(&dialog);
    QLineEdit name(&dialog),url(&dialog);QSpinBox interval(&dialog);QCheckBox enabled(&dialog);
    name.setText(it->name);url.setText(it->url);interval.setRange(5,10080);interval.setValue(it->updateIntervalMinutes);enabled.setChecked(it->enabled);
    form.addRow(QStringLiteral("Name"),&name);form.addRow(QStringLiteral("HTTP(S) URL"),&url);form.addRow(QStringLiteral("Update interval (minutes)"),&interval);form.addRow(QStringLiteral("Enabled"),&enabled);
    QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);form.addRow(&buttons);connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if(dialog.exec()!=QDialog::Accepted)return;Subscription updated=*it;updated.name=name.text();updated.url=url.text();updated.updateIntervalMinutes=interval.value();updated.enabled=enabled.isChecked();
    if(!profileRepository_->saveSubscription(updated)){QMessageBox::warning(this,QStringLiteral("Cannot update Subscription"),profileRepository_->lastError());return;}refreshProfileSubscriptions(pid);
}

void MainWindow::removeSelectedSubscription(){
    const QUuid profileId=activeProfileId();if(profileId.isNull()||!profileRepository_)return;
    auto* table=subscriptionTables_.value(profileId.toString(QUuid::WithoutBraces),nullptr);
    if(!table||table->currentRow()<0)return;
    const QUuid id(table->item(table->currentRow(),0)->data(Qt::UserRole).toString());
    const auto records=profileRepository_->subscriptions(profileId);
    const auto selected=std::find_if(records.cbegin(),records.cend(),[&](const Subscription& item){return item.id==id;});
    if(selected==records.cend())return;
    const auto servers=profileRepository_->servers(profileId);
    const auto ownedCount=std::count_if(servers.cbegin(),servers.cend(),[&](const Server& server){return server.subscriptionId==id;});
    const QString prompt=QStringLiteral("Remove subscription '%1' and its %2 managed server(s)? This cannot be undone.")
        .arg(selected->name).arg(ownedCount);
    QSettings confirmations;if(confirmations.value(QStringLiteral("general/confirmDestructive"),true).toBool()&&QMessageBox::question(this,QStringLiteral("Remove Subscription"),prompt,
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    if(!profileRepository_->removeSubscription(id)){
        QMessageBox::warning(this,QStringLiteral("Cannot remove Subscription"),profileRepository_->lastError());return;
    }
    refreshProfileServers(profileId);refreshProfileSubscriptions(profileId);
}
void MainWindow::refreshSubscriptions(){
    const QUuid profileId=activeProfileId();
    if(profileId.isNull()||!profileRepository_||!networkManager_){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open a Profile tab first."));return;}
    const auto list=profileRepository_->subscriptions(profileId);int count=0;
    for(const auto& subscription:list)if(subscription.enabled){fetchSubscription(subscription);++count;}
    if(count==0)QMessageBox::information(this,QStringLiteral("No subscriptions"),QStringLiteral("There are no enabled subscriptions in this Profile."));
}
void MainWindow::refreshDueSubscriptions(){
    if(!profileRepository_||!networkManager_)return;
    const QDateTime now=QDateTime::currentDateTimeUtc();
    for(const auto& profile:profileRepository_->profiles()){
        for(const auto& subscription:profileRepository_->subscriptions(profile.id)){
            if(!subscription.enabled||subscriptionsInFlight_.contains(subscription.id))continue;
            const QDateTime last=QDateTime::fromString(subscription.lastUpdatedUtc,Qt::ISODate);
            if(last.isValid()&&last.toUTC().secsTo(now)<subscription.updateIntervalMinutes*60)continue;
            fetchSubscription(subscription);
        }
    }
}
void MainWindow::fetchSubscription(const Subscription& subscription){
    if(!networkManager_||!profileRepository_||subscriptionsInFlight_.contains(subscription.id))return;
    subscriptionsInFlight_.insert(subscription.id);
    QNetworkRequest request{QUrl(subscription.url)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::NoLessSafeRedirectPolicy);
    auto* reply=networkManager_->get(request);
    QTimer::singleShot(30000,reply,[reply]{reply->abort();});
    connect(reply,&QNetworkReply::finished,this,[this,reply,subscription]{
        subscriptionsInFlight_.remove(subscription.id);
        const QByteArray data=reply->readAll();const auto networkError=reply->error();const QString networkMessage=reply->errorString();reply->deleteLater();
        if(networkError!=QNetworkReply::NoError){statusBar()->showMessage(subscription.name+QStringLiteral(": ")+networkMessage,10000);return;}
        if(data.size()>10*1024*1024){statusBar()->showMessage(subscription.name+QStringLiteral(": response exceeded 10 MiB limit"),10000);return;}
        const auto current=profileRepository_->subscriptions(subscription.profileId);
        const auto active=std::find_if(current.cbegin(),current.cend(),[&](const Subscription& item){return item.id==subscription.id;});
        if(active==current.cend()||!active->enabled||active->url!=subscription.url)return;
        const QString payload=SubscriptionPayloadDecoder::decode(data);ShareLinkParser parser;
        const auto parsed=parser.parseMany(payload,subscription.profileId);QList<Server> valid;
        for(const auto& item:parsed)if(item.server){
            Server server=*item.server;
            const QByteArray key=(subscription.id.toString()+QLatin1Char('|')+server.protocol+QLatin1Char('|')+server.address+QLatin1Char('|')+QString::number(server.port)+QLatin1Char('|')+server.settingsJson).toUtf8();
            server.id=QUuid::createUuidV5(subscription.profileId,key);server.subscriptionId=subscription.id;valid.append(server);
        }
        if(valid.isEmpty()){statusBar()->showMessage(subscription.name+QStringLiteral(": no valid links found; existing servers kept"),12000);return;}
        if(!profileRepository_->replaceSubscriptionServers(subscription.id,subscription.profileId,valid)){statusBar()->showMessage(subscription.name+QStringLiteral(": ")+profileRepository_->lastError(),12000);return;}
        profileRepository_->markSubscriptionUpdated(subscription.id,QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
        refreshProfileServers(subscription.profileId);refreshProfileSubscriptions(subscription.profileId);
        statusBar()->showMessage(subscription.name+QStringLiteral(": imported ")+QString::number(valid.size())+QStringLiteral(" servers"),10000);
    });
}
void MainWindow::startSelectedInstance(){const int row=instanceTable_->currentRow();if(row<0){QMessageBox::information(this,QStringLiteral("Select Instance"),QStringLiteral("Select an Instance in the Instances tab first."));return;}const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());if(!startInstance(id,false))return;}
void MainWindow::stopSelectedInstance(){const int row=instanceTable_->currentRow();if(row<0)return;const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());if(auto* validator=validationProcesses_.take(id)){validator->kill();validator->deleteLater();updateRuntimeState(id,InstanceState::Stopped);return;}if(!processManager_.stop(id))statusBar()->showMessage(QStringLiteral("Instance is not running."),5000);}
void MainWindow::restartSelectedInstance(){
    const int row=instanceTable_->currentRow();if(row<0)return;
    const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());
    if(auto* validator=validationProcesses_.take(id)){
        validator->kill();validator->deleteLater();updateRuntimeState(id,InstanceState::Stopped);
        QTimer::singleShot(0,this,[this,id]{startInstance(id,false);});return;
    }
    auto* process=processManager_.find(id);
    if(process&&process->isRunning()){
        connect(process,&CoreProcess::finished,this,[this,id](int,QProcess::ExitStatus){QTimer::singleShot(0,this,[this,id]{startInstance(id,false);});},Qt::SingleShotConnection);
        process->stop();
        return;
    }
    startInstance(id,false);
}

void MainWindow::startAllInstances(){for(const auto& x:registry_.all())startInstance(x.id,false);}
void MainWindow::stopAllInstances(){QSettings settings;if(settings.value(QStringLiteral("general/confirmStopAll"),true).toBool()&&QMessageBox::question(this,QStringLiteral("Stop all Instances"),QStringLiteral("Stop every running Instance?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;const auto pending=validationProcesses_.keys();for(const auto& id:pending){if(auto* validator=validationProcesses_.take(id)){validator->kill();validator->deleteLater();updateRuntimeState(id,InstanceState::Stopped);}}processManager_.stopAll();}
bool MainWindow::startInstance(const QUuid& id,bool useCurrentSelection){
    const Instance* current=registry_.find(id);if(!current||!repository_||!profileRepository_)return false;
    Instance instance=*current;
    if(instance.state==InstanceState::Running||instance.state==InstanceState::Starting){statusBar()->showMessage(instance.name+QStringLiteral(" is already active."),5000);return false;}
    if(instance.coreType==CoreType::External){statusBar()->showMessage(QStringLiteral("External core runtime is not configured for this Instance."),7000);return false;}
    if(useCurrentSelection&&instance.chainServerIds.isEmpty()){const QUuid pid=activeProfileId();auto* table=profileTables_.value(pid.toString(QUuid::WithoutBraces),nullptr);if(!pid.isNull()&&table&&table->currentRow()>=0){const QUuid serverId(table->item(table->currentRow(),0)->data(Qt::UserRole).toString());instance.profileId=pid;instance.serverId=serverId;}}
    if(instance.profileId.isNull()||(instance.serverId.isNull()&&instance.chainServerIds.isEmpty())){statusBar()->showMessage(instance.name+QStringLiteral(": choose a server or build a chain in a Profile tab first."),8000);return false;}
    const auto available=profileRepository_->servers(instance.profileId);
    QList<Server> selectedServers;
    if(!instance.chainServerIds.isEmpty()){
        QJsonArray legacyIds;
        for(const auto& nodeId:instance.chainServerIds)legacyIds.append(nodeId.toString(QUuid::WithoutBraces));
        Server legacyChain;legacyChain.profileId=instance.profileId;legacyChain.protocol=QStringLiteral("chain");
        legacyChain.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("serverIds"),legacyIds}}).toJson(QJsonDocument::Compact));
        const auto resolved=resolveChainServers(available,legacyChain);
        if(!resolved.ok()){statusBar()->showMessage(instance.name+QStringLiteral(": ")+resolved.error,10000);return false;}
        selectedServers=resolved.servers;
    }else{
        const auto selected=std::find_if(available.cbegin(),available.cend(),[&](const Server& server){return server.id==instance.serverId;});
        if(selected==available.cend()||!selected->enabled){
            statusBar()->showMessage(instance.name+QStringLiteral(": selected server is missing or disabled."),8000);return false;
        }
        const auto resolved=resolveChainServers(available,*selected);
        if(!resolved.ok()){
            QMessageBox::warning(this,QStringLiteral("Invalid Proxy Chain"),resolved.error);return false;
        }
        selectedServers=resolved.servers;
    }
    for(const auto& server:selectedServers){
        const QString protocol=server.protocol.toLower();
        const bool xrayProtocol=protocol==QStringLiteral("vless")||protocol==QStringLiteral("vmess")||protocol==QStringLiteral("trojan")||protocol==QStringLiteral("shadowsocks")||protocol==QStringLiteral("socks")||protocol==QStringLiteral("http");
        const bool singBoxProtocol=protocol==QStringLiteral("hysteria2")||protocol==QStringLiteral("tuic")||protocol==QStringLiteral("anytls")||protocol==QStringLiteral("naive")||protocol==QStringLiteral("wireguard");
        if(instance.coreType==CoreType::Xray&&singBoxProtocol){statusBar()->showMessage(instance.name+QStringLiteral(": ")+protocol+QStringLiteral(" requires the sing-box core. Change this Instance's Core in Edit Instance."),10000);return false;}
        if(instance.coreType==CoreType::SingBox&&xrayProtocol){statusBar()->showMessage(instance.name+QStringLiteral(": ")+protocol+QStringLiteral(" currently requires the Xray core. Change this Instance's Core in Edit Instance."),10000);return false;}
    }
    const QString dataDir=StoragePaths::instanceDirectory(id);
    if(!QDir().mkpath(dataDir)){QMessageBox::critical(this,QStringLiteral("Storage error"),QStringLiteral("Could not create Instance directory."));return false;}
    QString configPath,executable;QStringList arguments;QStringList validationArguments;QByteArray configBytes;QString apiSecret;bool configWritten=false;
    if(instance.coreType==CoreType::Xray){
        const auto built=XrayConfigBuilder().build(instance,selectedServers);if(!built.ok){QMessageBox::warning(this,QStringLiteral("Invalid Xray configuration"),built.error);return false;}
        configPath=dataDir+QStringLiteral("/config.json");configBytes=built.document.toJson(QJsonDocument::Indented);
        const QString overridePath=dataDir+QStringLiteral("/config.override.json");QFile overrideFile(overridePath);
        if(overrideFile.exists()){
            if(!overrideFile.open(QIODevice::ReadOnly)){QMessageBox::critical(this,QStringLiteral("Cannot read JSON override"),overrideFile.errorString());return false;}
            configBytes=overrideFile.readAll();QJsonParseError parseError;const auto overrideDocument=QJsonDocument::fromJson(configBytes,&parseError);
            if(parseError.error!=QJsonParseError::NoError||!overrideDocument.isObject()){QMessageBox::warning(this,QStringLiteral("Invalid JSON override"),parseError.errorString());return false;}
            const auto validation=XrayAdapter().validateConfig(configBytes);QString localError;
            if(!validation.valid||!validateLocalInboundPorts(overrideDocument,instance,&localError)){QMessageBox::warning(this,QStringLiteral("Invalid JSON override"),validation.valid?localError:validation.error);return false;}
        }
        const XrayAdapter adapter;executable=adapter.findExecutable(QCoreApplication::applicationDirPath());arguments=adapter.argumentsForConfig(configPath);validationArguments=coreValidationArguments(CoreType::Xray,configPath);
        if(executable.isEmpty()){QMessageBox::warning(this,QStringLiteral("Xray not found"),QStringLiteral("Install Xray, place it in PATH, or set COREDECK_XRAY_PATH."));return false;}
    } else {
        apiSecret=QUuid::createUuid().toString(QUuid::WithoutBraces)+QUuid::createUuid().toString(QUuid::WithoutBraces);
        const auto built=SingBoxConfigBuilder().build(instance,selectedServers,apiSecret);if(!built.ok){QMessageBox::warning(this,QStringLiteral("Invalid sing-box configuration"),built.error);return false;}
        configPath=dataDir+QStringLiteral("/config.singbox.json");configBytes=built.document.toJson(QJsonDocument::Indented);
        QSaveFile configFile(configPath);
        if(!configFile.open(QIODevice::WriteOnly)||configFile.write(configBytes)!=configBytes.size()||!configFile.commit()){QMessageBox::critical(this,QStringLiteral("Configuration write failed"),configFile.errorString());return false;}
        configWritten=true;
        const SingBoxAdapter adapter;executable=adapter.findExecutable(QCoreApplication::applicationDirPath());arguments=adapter.argumentsForConfig(configPath);
        if(executable.isEmpty()){QMessageBox::warning(this,QStringLiteral("sing-box not found"),QStringLiteral("Install sing-box, place it in PATH or the portable cores directory, or set COREDECK_SINGBOX_PATH."));return false;}
        validationArguments=coreValidationArguments(CoreType::SingBox,configPath);
    }
    if(!configWritten){
        QSaveFile file(configPath);
        if(!file.open(QIODevice::WriteOnly)||file.write(configBytes)!=configBytes.size()||!file.commit()){QMessageBox::critical(this,QStringLiteral("Configuration write failed"),file.errorString());return false;}
    }
    QString error;if(!registry_.update(instance,&error)||!repository_->save(instance)){QMessageBox::critical(this,QStringLiteral("Instance save failed"),error.isEmpty()?repository_->lastError():error);return false;}
    if(validationArguments.isEmpty()){statusBar()->showMessage(QStringLiteral("No validator is available for the selected Core."),7000);return false;}
    if(instance.coreType==CoreType::SingBox)singBoxApiSecrets_.insert(id,apiSecret);
    updateRuntimeState(id,InstanceState::Starting);
    auto* validator=new QProcess(this);
    validator->setProcessChannelMode(QProcess::MergedChannels);
    validationProcesses_.insert(id,validator);
    connect(validator,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,
        [this,id,validator,executable,arguments,dataDir](int exitCode,QProcess::ExitStatus exitStatus){
            if(validationProcesses_.value(id)!=validator){validator->deleteLater();return;}
            validationProcesses_.remove(id);
            const bool timedOut=validator->property("validationTimedOut").toBool();
            const QString output=QString::fromLocal8Bit(validator->readAll()).trimmed();
            validator->deleteLater();
            if(!timedOut&&exitStatus==QProcess::NormalExit&&exitCode==0){
                launchValidatedInstance(id,executable,arguments,dataDir);
                return;
            }
            updateRuntimeState(id,InstanceState::Failed);
            const QString detail=timedOut?QStringLiteral("Core configuration validation timed out.")
                :(output.isEmpty()?QStringLiteral("The selected Core rejected the generated configuration."):output);
            const Instance* failed=registry_.find(id);
            statusBar()->showMessage(failed?failed->name+QStringLiteral(": ")+detail:detail,12000);
        });
    connect(validator,&QProcess::errorOccurred,this,[this,id,validator](QProcess::ProcessError processError){
        if(processError!=QProcess::FailedToStart||validationProcesses_.value(id)!=validator)return;
        validationProcesses_.remove(id);
        const QString detail=validator->errorString();
        validator->deleteLater();
        updateRuntimeState(id,InstanceState::Failed);
        statusBar()->showMessage(QStringLiteral("Core configuration validator could not start: ")+detail,10000);
    });
    QTimer::singleShot(15000,validator,[validator]{
        if(validator->state()!=QProcess::NotRunning){
            validator->setProperty("validationTimedOut",true);
            validator->kill();
        }
    });
    validator->start(executable,validationArguments);
    return true;
}

void MainWindow::launchValidatedInstance(const QUuid& id,const QString& executable,const QStringList& arguments,const QString& dataDir){
    const Instance* instance=registry_.find(id);
    if(!instance||instance->state!=InstanceState::Starting)return;
    auto* process=processManager_.start(id,executable,arguments,dataDir);
    if(!process){
        updateRuntimeState(id,InstanceState::Failed);
        statusBar()->showMessage(instance->name+QStringLiteral(": could not start process supervisor."),7000);
        return;
    }
    connect(process,&CoreProcess::stateChanged,this,[this,id](InstanceState state){updateRuntimeState(id,state);});
    connect(process,&CoreProcess::logMessage,this,[this,id,dataDir](const QString& message){
        const QString record=QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)+QStringLiteral("  ")+message+QStringLiteral("\n");
        QString logError;
        if(!RotatingLog::append(dataDir+QStringLiteral("/core.log"),record,5*1024*1024,3,&logError))
            statusBar()->showMessage(QStringLiteral("Could not write Instance log: ")+logError,10000);
        statusBar()->showMessage(id.toString(QUuid::WithoutBraces).left(8)+QStringLiteral(": ")+message.trimmed(),6000);
    });
    connect(process,&CoreProcess::processError,this,[this,id](const QString& message){statusBar()->showMessage(id.toString(QUuid::WithoutBraces).left(8)+QStringLiteral(": ")+message,10000);});
    connect(process,&CoreProcess::finished,this,[this,id](int,QProcess::ExitStatus){scheduleCrashRecovery(id);});
}
void MainWindow::updateRuntimeState(const QUuid& id,InstanceState state){
    QString error;if(!registry_.setState(id,state,&error))return;
    if(state==InstanceState::Running) {
        runtimeStartedAt_.insert(id,QDateTime::currentDateTimeUtc());
        crashRestartAttempts_.remove(id);
    } else if(state==InstanceState::Stopped||state==InstanceState::Failed) {
        runtimeStartedAt_.remove(id);
    }
    const Instance* item=registry_.find(id);
    if(item)appendCoreDeckEvent(QStringLiteral("Instance '%1' changed state to %2").arg(item->name,instanceStateName(state)));
    if(state==InstanceState::Starting){
        trafficCounters_.insert(id,qMakePair(quint64(0),quint64(0)));
        trafficCoreCounters_.insert(id,qMakePair(quint64(0),quint64(0)));
        trafficRates_.insert(id,qMakePair(quint64(0),quint64(0)));
        trafficSampleTimes_.remove(id);
    }
    if(item&&item->coreType==CoreType::SingBox){
        if(state==InstanceState::Starting){
            stopSingBoxTrafficStream(id);
            trafficStreamFailures_.remove(id);
        }else if(state==InstanceState::Running){
            startSingBoxTrafficStream(*item);
        }else{
            stopSingBoxTrafficStream(id);
            singBoxApiSecrets_.remove(id);
        }
    }
    if(repository_&&item&&!repository_->save(*item))statusBar()->showMessage(repository_->lastError(),10000);
    refreshInstances();
}
void MainWindow::scheduleCrashRecovery(const QUuid& id){
    QTimer::singleShot(0,this,[this,id]{
        const Instance* item=registry_.find(id);
        if(!item||item->state!=InstanceState::Failed)return;
        const int attempt=crashRestartAttempts_.value(id,0);
        if(attempt>=3){
            statusBar()->showMessage(item->name+QStringLiteral(": automatic recovery stopped after 3 failed restarts. Check the Instance log."),12000);
            return;
        }
        static constexpr int delaysMs[]{1000,3000,8000};
        crashRestartAttempts_.insert(id,attempt+1);
        const int delay=delaysMs[attempt];
        statusBar()->showMessage(item->name+QStringLiteral(": core exited unexpectedly; restart ")+QString::number(attempt+1)+QStringLiteral("/3 in ")+QString::number(delay/1000)+QStringLiteral("s."),8000);
        QTimer::singleShot(delay,this,[this,id]{
            const Instance* current=registry_.find(id);
            if(current&&current->state==InstanceState::Failed)startInstance(id,false);
        });
    });
}
void MainWindow::buildChain(const QUuid& existingChainId){
    if(!profileRepository_||!chainNodesList_){QMessageBox::information(this,QStringLiteral("Add Server"),QStringLiteral("The Profile server workspace is not available."));return;}
    QUuid profileId=activeProfileId();
    if(profileId.isNull()&&instanceTable_&&instanceTable_->currentRow()>=0){
        const QUuid instanceId(instanceTable_->item(instanceTable_->currentRow(),0)->data(Qt::UserRole).toString());
        const Instance* instance=registry_.find(instanceId);if(instance)profileId=instance->profileId;
    }
    if(profileId.isNull()){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open the Profile that should contain this Chain, then choose Add → Server → Proxy Chain."));return;}
    const auto servers=profileRepository_->servers(profileId);
    QList<Server> eligible;for(const auto& server:servers)if(server.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)!=0)eligible.append(server);
    eligible.erase(std::remove_if(eligible.begin(),eligible.end(),[](const Server& server){return !server.enabled;}),eligible.end());
    if(eligible.size()<2){QMessageBox::information(this,QStringLiteral("Not enough servers"),QStringLiteral("A Proxy Chain requires at least two enabled server entries in this Profile."));return;}
    const QUuid editingChainId=existingChainId;
    QHash<QUuid,int> selectedOrder;
    if(!editingChainId.isNull()){
        const auto existing=std::find_if(servers.cbegin(),servers.cend(),[&](const Server& server){return server.id==editingChainId&&server.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0;});
        if(existing==servers.cend()){QMessageBox::warning(this,QStringLiteral("Chain not found"),QStringLiteral("The selected Chain no longer exists in this Profile."));return;}
        const auto json=QJsonDocument::fromJson(existing->settingsJson.toUtf8()).object();
        const auto ids=json.value(QStringLiteral("serverIds")).toArray();
        for(int i=0;i<ids.size();++i)if(ids.at(i).isString())selectedOrder.insert(QUuid(ids.at(i).toString()),i);
    }
    QList<Server> ordered=eligible;
    std::stable_sort(ordered.begin(),ordered.end(),[&](const Server& left,const Server& right){
        const bool leftSelected=selectedOrder.contains(left.id),rightSelected=selectedOrder.contains(right.id);
        if(leftSelected!=rightSelected)return leftSelected;
        if(leftSelected)return selectedOrder.value(left.id)<selectedOrder.value(right.id);
        return left.sortOrder<right.sortOrder;
    });
    chainNodesList_->clear();
    for(const auto& server:ordered){
        auto* item=new QListWidgetItem(server.name+QStringLiteral("  ·  ")+server.protocol.toUpper()+QStringLiteral("  ·  ")+server.address+QLatin1Char(':')+QString::number(server.port),chainNodesList_);
        item->setData(Qt::UserRole,server.id.toString(QUuid::WithoutBraces));
        item->setFlags(item->flags()|Qt::ItemIsUserCheckable|Qt::ItemIsDragEnabled|Qt::ItemIsDropEnabled);
        item->setCheckState(selectedOrder.contains(server.id)&&server.enabled?Qt::Checked:Qt::Unchecked);
        if(!server.enabled){item->setCheckState(Qt::Unchecked);item->setFlags(item->flags()&~Qt::ItemIsEnabled);item->setText(item->text()+QStringLiteral("  ·  DISABLED"));}
    }
    QWidget* chainPage=chainNodesList_->parentWidget();
    if(chainPage){chainPage->setProperty("profileId",profileId.toString(QUuid::WithoutBraces));chainPage->setProperty("editingChainId",editingChainId.toString(QUuid::WithoutBraces));}
    QString profileName=QStringLiteral("Selected Profile");
    for(const auto& profile:profileRepository_->profiles())if(profile.id==profileId){profileName=profile.name;break;}
    if(chainSummary_)chainSummary_->setText(QStringLiteral("Profile: %1\n%2\nSelect at least two enabled servers. Drag rows to set entry-to-exit order. This Chain will be saved as a Server in this Profile.")
        .arg(profileName,editingChainId.isNull()?QStringLiteral("Create a new Proxy Chain."):QStringLiteral("Edit the selected Proxy Chain.")));
    workspaceTabs_->setCurrentIndex(3);
}
void MainWindow::saveChainFromPage(){
    if(!chainNodesList_||!profileRepository_)return;
    QWidget* chainPage=chainNodesList_->parentWidget();if(!chainPage)return;
    const QUuid profileId(chainPage->property("profileId").toString());
    const QUuid editingChainId(chainPage->property("editingChainId").toString());
    if(profileId.isNull())return;
    QJsonArray ids;
    QSet<QUuid> selectedIds;
    const auto availableServers=profileRepository_->servers(profileId);
    for(int i=0;i<chainNodesList_->count();++i){
        const auto* item=chainNodesList_->item(i);
        if(item->checkState()!=Qt::Checked)continue;
        const QUuid id(item->data(Qt::UserRole).toString());
        const auto server=std::find_if(availableServers.cbegin(),availableServers.cend(),[&](const Server& candidate){return candidate.id==id;});
        if(id.isNull()||selectedIds.contains(id)||server==availableServers.cend()||!server->enabled||server->protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0){
            QMessageBox::warning(this,QStringLiteral("Chain not saved"),QStringLiteral("A selected Hop is duplicated, missing, disabled or is itself a Chain. Reload the Profile server list and try again."));return;
        }
        selectedIds.insert(id);
        ids.append(id.toString(QUuid::WithoutBraces));
    }
    if(ids.size()<2){QMessageBox::warning(this,QStringLiteral("Chain not saved"),QStringLiteral("Select at least two enabled servers."));return;}
    QString chainName;
    Server chain;
    if(!editingChainId.isNull()){
        const auto existing=profileRepository_->servers(profileId);
        const auto it=std::find_if(existing.cbegin(),existing.cend(),[&](const Server& server){return server.id==editingChainId;});
        if(it==existing.cend()||it->protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)!=0){QMessageBox::warning(this,QStringLiteral("Chain not found"),QStringLiteral("The selected Proxy Chain no longer exists in this Profile."));return;}
        chain=*it;chainName=chain.name;
    }else chainName=QStringLiteral("New Proxy Chain");
    bool nameAccepted=false;
    chainName=QInputDialog::getText(this,editingChainId.isNull()?QStringLiteral("Save Proxy Chain"):QStringLiteral("Rename / Save Proxy Chain"),
        QStringLiteral("Chain name:"),QLineEdit::Normal,chainName,&nameAccepted);
    if(!nameAccepted)return;
    if(chainName.trimmed().isEmpty()){QMessageBox::warning(this,QStringLiteral("Invalid Chain name"),QStringLiteral("Enter a name for this Chain."));return;}
    chain.profileId=profileId;chain.name=chainName.trimmed();chain.protocol=QStringLiteral("chain");chain.address=QStringLiteral("chain");chain.port=1;
    chain.subscriptionId={};chain.settingsJson=QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("serverIds"),ids}}).toJson(QJsonDocument::Compact));
    if(!profileRepository_->saveServer(chain)){QMessageBox::warning(this,QStringLiteral("Cannot save Chain"),profileRepository_->lastError());return;}
    refreshProfileServers(profileId);
    for(int tab=0;tab<workspaceTabs_->count();++tab)if(QUuid(workspaceTabs_->widget(tab)->property("profileId").toString())==profileId){workspaceTabs_->setCurrentIndex(tab);break;}
    statusBar()->showMessage(QStringLiteral("Saved Proxy Chain '%1' as a Server in this Profile. Assign it to an Instance from Edit Instance.").arg(chain.name),8000);
}
void MainWindow::resizeEvent(QResizeEvent* event){
    QMainWindow::resizeEvent(event);
    const bool compact=width()<1100;
    if(auto* sidebar=findChild<QFrame*>(QStringLiteral("coredeckSidebar"))){
        const bool wasCompact=sidebar->property("compactMode").toBool();
        sidebar->setProperty("compactMode",compact);
        if(compact!=wasCompact){
            for(const QString& name:{QStringLiteral("instancesSidebarSubmenu"),QStringLiteral("profilesSidebarSubmenu")}){
                if(auto* list=findChild<QListWidget*>(name)){
                    if(compact){list->setProperty("expandedBeforeCompact",list->isVisible());list->hide();}
                    else list->setVisible(list->property("expandedBeforeCompact").toBool());
                }
            }
        }
        sidebar->setFixedWidth(compact?64:240);
        if(auto* active=findChild<QFrame*>(QStringLiteral("activeInstanceCard")))active->setVisible(!compact);
        for(const QString& name:{QStringLiteral("sidebarRuntimeHeading"),QStringLiteral("sidebarConfigureHeading"),QStringLiteral("sidebarAppHeading"),QStringLiteral("sidebarRunningCaption")}){
            if(auto* label=findChild<QLabel*>(name))label->setVisible(!compact);
        }
        for(const QString& name:{QStringLiteral("instancesSidebarSubmenu"),QStringLiteral("profilesSidebarSubmenu")}){
            if(auto* list=findChild<QListWidget*>(name)){
                if(compact)list->hide();
                else{
                    QSettings settings;
                    const QString key=name==QStringLiteral("instancesSidebarSubmenu")?QStringLiteral("ui/sidebar/instancesExpanded"):QStringLiteral("ui/sidebar/profilesExpanded");
                    list->setVisible(settings.value(key,false).toBool());
                }
            }
        }
        for(auto* button:sidebar->findChildren<QPushButton*>()){
            if(!button->property("navButton").toBool())continue;
            const QString label=button->property("fullLabel").toString();
            button->setText(compact?QString():label);
            button->setToolTip(compact?label:QString());
            button->setProperty("compact",compact);
            button->setMinimumWidth(compact?42:0);
            button->setMaximumWidth(compact?42:QWIDGETSIZE_MAX);
            button->style()->unpolish(button);button->style()->polish(button);
        }
        if(auto* start=findChild<QPushButton*>(QStringLiteral("sidebarStartAllButton"))){
            start->setText(compact?QString():QStringLiteral("Start All"));
            start->setToolTip(compact?QStringLiteral("Start All"):QString());
            start->setMinimumWidth(compact?42:0);start->setMaximumWidth(compact?42:QWIDGETSIZE_MAX);
        }
        if(auto* stop=findChild<QPushButton*>(QStringLiteral("sidebarStopAllButton"))){
            stop->setText(compact?QString():QStringLiteral("Stop All"));
            stop->setToolTip(compact?QStringLiteral("Stop All"):QString());
            stop->setMinimumWidth(compact?42:0);stop->setMaximumWidth(compact?42:QWIDGETSIZE_MAX);
        }
    }
    if(auto* layout=findChild<QHBoxLayout*>(QStringLiteral("instanceWorkspaceLayout")))
        layout->setDirection(width()<760?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
}
void MainWindow::refreshInstanceDetails(){
    auto setValue=[this](const QString& objectName,const QString& value){
        if(auto* label=findChild<QLabel*>(objectName))label->setText(value);
    };
    const int row=instanceTable_?instanceTable_->currentRow():-1;
    if(row<0||!instanceTable_->item(row,0)){
        setValue(QStringLiteral("instanceTipCommand"),QStringLiteral("Select an Instance first"));
        setValue(QStringLiteral("instanceDetailName"),QStringLiteral("Select an Instance"));
        setValue(QStringLiteral("instanceDetailStatus"),QStringLiteral("○ STOPPED"));
        setValue(QStringLiteral("instanceDetailCore"),QStringLiteral("—"));
        setValue(QStringLiteral("instanceDetailProfile"),QStringLiteral("—"));
        setValue(QStringLiteral("instanceDetailOutbound"),QStringLiteral("—"));
        setValue(QStringLiteral("instanceDetailChain"),QStringLiteral("—"));
        setValue(QStringLiteral("instanceDetailPorts"),QStringLiteral("—"));
        setValue(QStringLiteral("instanceDetailAutoStart"),QStringLiteral("—"));
        setValue(QStringLiteral("instanceDetailTraffic"),QStringLiteral("—"));
        return;
    }
    const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());
    const Instance* instance=registry_.find(id);if(!instance)return;
    const auto traffic=trafficCounters_.value(id);
    QString outbound=instanceTable_->item(row,3)?instanceTable_->item(row,3)->text():QStringLiteral("—");
    setValue(QStringLiteral("instanceTipCommand"),QStringLiteral("--proxy-server=socks5://127.0.0.1:%1").arg(instance->socksPort));
    setValue(QStringLiteral("instanceDetailName"),instance->name);
    setValue(QStringLiteral("instanceDetailStatus"),(instance->state==InstanceState::Running?QStringLiteral("● RUNNING"):QStringLiteral("○ STOPPED")));
    if(auto* status=findChild<QLabel*>(QStringLiteral("instanceDetailStatus")))status->setStyleSheet(instance->state==InstanceState::Running?QStringLiteral("font-size:10px;font-weight:700;color:#3FCF8E;"):QStringLiteral("font-size:10px;font-weight:700;color:palette(text);"));
    setValue(QStringLiteral("instanceDetailCore"),coreTypeName(instance->coreType));
    setValue(QStringLiteral("instanceDetailProfile"),instanceTable_->item(row,2)?instanceTable_->item(row,2)->text():QStringLiteral("—"));
    setValue(QStringLiteral("instanceDetailOutbound"),outbound);
    setValue(QStringLiteral("instanceDetailChain"),instance->chainServerIds.isEmpty()?QStringLiteral("Direct"):QStringLiteral("%1 ordered hops").arg(instance->chainServerIds.size()));
    setValue(QStringLiteral("instanceDetailPorts"),QStringLiteral("SOCKS :%1  ·  HTTP :%2").arg(instance->socksPort).arg(instance->httpPort));
    setValue(QStringLiteral("instanceDetailAutoStart"),instance->autoStart?QStringLiteral("Enabled"):QStringLiteral("Disabled"));
    setValue(QStringLiteral("instanceDetailTraffic"),QStringLiteral("↑ %1  ·  ↓ %2").arg(formatTrafficBytes(traffic.first),formatTrafficBytes(traffic.second)));
}
void MainWindow::addDailyTraffic(quint64 upload,quint64 download){
    const QDate today=QDate::currentDate();
    QSettings settings;
    bool changed=false;
    if(dailyTrafficDate_!=today){
        dailyTrafficDate_=today;changed=true;
        const QString storedDate=settings.value(QStringLiteral("traffic/daily/date")).toString();
        if(storedDate==today.toString(Qt::ISODate)){
            dailyTrafficTotals_.first=settings.value(QStringLiteral("traffic/daily/upload"),0).toULongLong();
            dailyTrafficTotals_.second=settings.value(QStringLiteral("traffic/daily/download"),0).toULongLong();
        }else dailyTrafficTotals_=qMakePair(quint64(0),quint64(0));
    }
    if(upload||download){
        dailyTrafficTotals_.first+=upload;dailyTrafficTotals_.second+=download;changed=true;
    }
    if(changed){
        settings.setValue(QStringLiteral("traffic/daily/date"),today.toString(Qt::ISODate));
        settings.setValue(QStringLiteral("traffic/daily/upload"),QVariant::fromValue<qulonglong>(dailyTrafficTotals_.first));
        settings.setValue(QStringLiteral("traffic/daily/download"),QVariant::fromValue<qulonglong>(dailyTrafficTotals_.second));
    }
    if(serversSummaryLabel_)serversSummaryLabel_->setText(formatTrafficBytes(dailyTrafficTotals_.first+dailyTrafficTotals_.second));
}
void MainWindow::refreshConfigEditor(){
    if(!configEditorInstanceSelector_||!configEditorText_||!configEditorModeSelector_)return;
    const QUuid id(configEditorInstanceSelector_->currentData().toString());
    const Instance* instance=registry_.find(id);
    const bool raw=configEditorModeSelector_->currentData().toString()==QStringLiteral("raw");
    configEditorText_->setReadOnly(!raw);
    if(!instance){
        configEditorText_->clear();
        if(configEditorStatus_)configEditorStatus_->setText(QStringLiteral("Select an Instance to inspect its configuration."));
        return;
    }
    const QString directory=StoragePaths::instanceDirectory(id);
    const QString generatedPath=directory+QStringLiteral("/config.json");
    const QString overridePath=directory+QStringLiteral("/config.override.json");
    const QString path=raw&&QFile::exists(overridePath)?overridePath:generatedPath;
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)){
        configEditorText_->clear();
        if(configEditorStatus_)configEditorStatus_->setText(QStringLiteral("No generated config exists yet. Start this Instance once to create its first configuration."));
        return;
    }
    const QByteArray contents=file.readAll();
    if(raw){
        configEditorText_->setPlainText(QString::fromUtf8(contents));
    }else{
        QJsonParseError parseError;const auto document=QJsonDocument::fromJson(contents,&parseError);
        configEditorText_->setPlainText(parseError.error==QJsonParseError::NoError&&document.isObject()
            ?QString::fromUtf8(QJsonDocument(redactConfigSecrets(document.object()).toObject()).toJson(QJsonDocument::Indented))
            :QString::fromUtf8(contents));
    }
    if(configEditorStatus_)configEditorStatus_->setText(raw
        ?QStringLiteral("RAW OVERRIDE · editable\nSecrets are visible in this mode. Changes are validated before saving.")
        :QStringLiteral("GENERATED · read-only\nPasswords, UUIDs and keys are masked in this view."));
}
QString MainWindow::configEditorJson() const {
    return configEditorText_ ? configEditorText_->toPlainText() : QString();
}
QString MainWindow::configEditorStatus() const {
    return configEditorStatus_ ? configEditorStatus_->text() : QStringLiteral("Select an Instance to inspect its configuration.");
}
QString MainWindow::configEditorMode() const {
    return configEditorModeSelector_ ? configEditorModeSelector_->currentData().toString() : QStringLiteral("generated");
}
void MainWindow::openConfigEditorFromUi(const QString& instanceValue, const QString& modeValue) {
    if (!configEditorInstanceSelector_ || !configEditorModeSelector_) return;
    QString id = instanceValue.trimmed();
    if (id.isEmpty()) id = selectedInstanceId();
    if (id.isEmpty() && configEditorInstanceSelector_->count() > 0)
        id = configEditorInstanceSelector_->itemData(0).toString();
    const int instanceIndex = configEditorInstanceSelector_->findData(id);
    if (instanceIndex >= 0) configEditorInstanceSelector_->setCurrentIndex(instanceIndex);
    const QString mode = modeValue.trimmed().toLower() == QStringLiteral("raw") ? QStringLiteral("raw") : QStringLiteral("generated");
    const int modeIndex = configEditorModeSelector_->findData(mode);
    if (modeIndex >= 0 && configEditorModeSelector_->currentData().toString() != mode) {
        if (mode == QStringLiteral("raw") &&
            QMessageBox::question(this, QStringLiteral("Reveal raw configuration"),
                QStringLiteral("Raw configuration may contain passwords, UUIDs and private keys. Reveal these secrets in the editor?")) != QMessageBox::Yes) {
            configEditorModeSelector_->setCurrentIndex(configEditorModeSelector_->findData(QStringLiteral("generated")));
        } else {
            const QSignalBlocker blocker(configEditorModeSelector_);
            configEditorModeSelector_->setCurrentIndex(modeIndex);
        }
    }
    refreshConfigEditor();
    emit uiDataChanged();
}
void MainWindow::setConfigEditorTextFromUi(const QString& text) {
    if (configEditorText_ && configEditorText_->toPlainText() != text)
        configEditorText_->setPlainText(text);
}
void MainWindow::formatConfigEditorFromUi() {
    if (!configEditorText_) return;
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(configEditorText_->toPlainText().toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        if (configEditorStatus_) configEditorStatus_->setText(QStringLiteral("Invalid JSON: %1").arg(error.errorString()));
        emit uiDataChanged();
        return;
    }
    configEditorText_->setPlainText(QString::fromUtf8(document.toJson(QJsonDocument::Indented)));
    if (configEditorStatus_) configEditorStatus_->setText(QStringLiteral("VALID JSON · formatted. Save to run core validation and persist the override."));
    emit uiDataChanged();
}
void MainWindow::saveConfigEditorFromUi(bool restart) {
    saveConfigEditor(restart);
    emit uiDataChanged();
}
void MainWindow::exportConfigEditorFromUi() {
    exportConfigEditor();
}
void MainWindow::copyConfigEditorFromUi(const QString& text) {
    QApplication::clipboard()->setText(text);
}
void MainWindow::discardConfigOverrideFromUi() {
    if (!configEditorInstanceSelector_) return;
    const QUuid id(configEditorInstanceSelector_->currentData().toString());
    if (id.isNull()) return;
    const QString path = StoragePaths::instanceDirectory(id) + QStringLiteral("/config.override.json");
    if (QFile::exists(path) &&
        QMessageBox::question(this, QStringLiteral("Discard raw override"),
            QStringLiteral("Remove this Instance's raw override and return to generated configuration?")) == QMessageBox::Yes) {
        if (!QFile::remove(path)) {
            QMessageBox::warning(this, QStringLiteral("Discard failed"), QStringLiteral("Could not remove the override file."));
            return;
        }
        if (configEditorModeSelector_)
            configEditorModeSelector_->setCurrentIndex(configEditorModeSelector_->findData(QStringLiteral("generated")));
        refreshConfigEditor();
        emit uiDataChanged();
    }
}
void MainWindow::saveConfigEditor(bool restart){
    if(!configEditorInstanceSelector_||!configEditorText_||!configEditorModeSelector_)return;
    if(configEditorModeSelector_->currentData().toString()!=QStringLiteral("raw")){
        QMessageBox::information(this,QStringLiteral("Generated configuration"),QStringLiteral("Switch to Raw override mode before editing or saving configuration."));
        return;
    }
    const QUuid id(configEditorInstanceSelector_->currentData().toString());
    const Instance* instance=registry_.find(id);if(!instance)return;
    const QByteArray json=configEditorText_->toPlainText().toUtf8();
    QJsonParseError parseError;const auto document=QJsonDocument::fromJson(json,&parseError);
    if(parseError.error!=QJsonParseError::NoError||!document.isObject()){
        if(configEditorStatus_)configEditorStatus_->setText(QStringLiteral("JSON syntax error: %1").arg(parseError.errorString()));
        QMessageBox::warning(this,QStringLiteral("Invalid JSON"),parseError.errorString());return;
    }
    const auto validation=instance->coreType==CoreType::Xray
        ?XrayAdapter().validateConfig(json):SingBoxAdapter().validateConfig(json);
    if(!validation.valid){
        if(configEditorStatus_)configEditorStatus_->setText(QStringLiteral("Core validation failed: %1").arg(validation.error));
        QMessageBox::warning(this,QStringLiteral("Core validation failed"),validation.error);return;
    }
    if(instance->coreType==CoreType::Xray){
        QString localError;
        if(!validateLocalInboundPorts(document,*instance,&localError)){
            if(configEditorStatus_)configEditorStatus_->setText(localError);
            QMessageBox::warning(this,QStringLiteral("Inbound port validation"),localError);return;
        }
    }
    const QString path=StoragePaths::instanceDirectory(id)+QStringLiteral("/config.override.json");
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly)||file.write(json)!=json.size()||!file.commit()){
        QMessageBox::critical(this,QStringLiteral("Save failed"),file.errorString());return;
    }
    appendCoreDeckEvent(QStringLiteral("Config override saved for Instance '%1'").arg(instance->name));
    refreshInstances();
    if(configEditorStatus_)configEditorStatus_->setText(QStringLiteral("VALID · raw override saved atomically."));
    if(restart&&instance->state!=InstanceState::Stopped&&instance->state!=InstanceState::Failed){
        for(int row=0;row<instanceTable_->rowCount();++row)
            if(instanceTable_->item(row,0)&&QUuid(instanceTable_->item(row,0)->data(Qt::UserRole).toString())==id){
                instanceTable_->setCurrentCell(row,0);instanceTable_->selectRow(row);break;
            }
        restartSelectedInstance();
    }
}
void MainWindow::exportConfigEditor(){
    if(!configEditorText_)return;
    const QString path=QFileDialog::getSaveFileName(this,QStringLiteral("Export Instance configuration"),QStringLiteral("config.json"),QStringLiteral("JSON files (*.json)"));
    if(path.isEmpty())return;
    QSaveFile file(path);
    const QByteArray bytes=configEditorText_->toPlainText().toUtf8();
    if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())
        QMessageBox::warning(this,QStringLiteral("Export failed"),file.errorString());
}
void MainWindow::editRawConfig(){
    const int row=instanceTable_->currentRow();if(row<0){QMessageBox::information(this,QStringLiteral("Select Instance"),QStringLiteral("Select an Instance first."));return;}
    const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());
    const QString directory=StoragePaths::instanceDirectory(id);
    const QString overridePath=directory+QStringLiteral("/config.override.json");const QString generatedPath=directory+QStringLiteral("/config.json");
    QFile source(QFile::exists(overridePath)?overridePath:generatedPath);
    if(!source.open(QIODevice::ReadOnly)){QMessageBox::information(this,QStringLiteral("No generated config"),QStringLiteral("Select a server and press Start once to generate the initial config, then edit it here."));return;}
    const QString original=QString::fromUtf8(source.readAll());source.close();
    QDialog dialog(this);dialog.setWindowTitle(QStringLiteral("Raw Xray JSON — ")+instanceTable_->item(row,0)->text());dialog.resize(900,680);
    auto* layout=new QVBoxLayout(&dialog);auto* editor=new QPlainTextEdit(&dialog);editor->setLineWrapMode(QPlainTextEdit::NoWrap);editor->setPlainText(original);new JsonSyntaxHighlighter(editor->document());layout->addWidget(editor);
    QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);auto* reset=buttons.addButton(QStringLiteral("Use Generated Config"),QDialogButtonBox::ResetRole);layout->addWidget(&buttons);
    connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(&buttons,&QDialogButtonBox::accepted,&dialog,[this,&dialog,editor,overridePath,id,original]{
        const QByteArray json=editor->toPlainText().toUtf8();QJsonParseError parseError;const auto document=QJsonDocument::fromJson(json,&parseError);
        if(parseError.error!=QJsonParseError::NoError||!document.isObject()){QMessageBox::warning(&dialog,QStringLiteral("Invalid JSON"),parseError.errorString());return;}
        const auto* instance=registry_.find(id);if(!instance)return;
        const auto validation=XrayAdapter().validateConfig(json);QString localError;
        if(!validation.valid||!validateLocalInboundPorts(document,*instance,&localError)){QMessageBox::warning(&dialog,QStringLiteral("Invalid Xray config"),validation.valid?localError:validation.error);return;}
        QDialog review(&dialog);review.setWindowTitle(QStringLiteral("Review JSON changes"));review.resize(1000,620);
        auto* reviewLayout=new QVBoxLayout(&review);reviewLayout->addWidget(new QLabel(QStringLiteral("Compare the current configuration with the proposed override before applying it."),&review));
        auto* columns=new QHBoxLayout;auto* before=new QPlainTextEdit(&review);auto* after=new QPlainTextEdit(&review);
        before->setReadOnly(true);after->setReadOnly(true);before->setLineWrapMode(QPlainTextEdit::NoWrap);after->setLineWrapMode(QPlainTextEdit::NoWrap);
        before->setPlainText(original);after->setPlainText(QString::fromUtf8(json));new JsonSyntaxHighlighter(before->document());new JsonSyntaxHighlighter(after->document());
        auto* beforeColumn=new QVBoxLayout;beforeColumn->addWidget(new QLabel(QStringLiteral("Current"),&review));beforeColumn->addWidget(before);
        auto* afterColumn=new QVBoxLayout;afterColumn->addWidget(new QLabel(QStringLiteral("Proposed"),&review));afterColumn->addWidget(after);
        columns->addLayout(beforeColumn,1);columns->addLayout(afterColumn,1);reviewLayout->addLayout(columns,1);
        QDialogButtonBox reviewButtons(QDialogButtonBox::Apply|QDialogButtonBox::Cancel,&review);reviewLayout->addWidget(&reviewButtons);
        connect(&reviewButtons,&QDialogButtonBox::accepted,&review,&QDialog::accept);connect(&reviewButtons,&QDialogButtonBox::rejected,&review,&QDialog::reject);
        if(review.exec()!=QDialog::Accepted)return;
        QSaveFile file(overridePath);if(!file.open(QIODevice::WriteOnly)||file.write(json)!=json.size()||!file.commit()){QMessageBox::critical(&dialog,QStringLiteral("Save failed"),file.errorString());return;}
        dialog.accept();
    });
    connect(reset,&QPushButton::clicked,&dialog,[&dialog,overridePath]{QFile::remove(overridePath);dialog.accept();});
    dialog.exec();
}

void MainWindow::manageCores(){
    QSettings settings;
    QDialog dialog(this);dialog.setWindowTitle(QStringLiteral("Core Manager"));dialog.resize(760,360);
    auto* layout=new QVBoxLayout(&dialog);auto* form=new QFormLayout;
    QLineEdit xrayPath(&dialog),singBoxPath(&dialog);xrayPath.setText(settings.value(QStringLiteral("cores/xrayPath")).toString());singBoxPath.setText(settings.value(QStringLiteral("cores/singBoxPath")).toString());
    auto makePathRow=[&](QLineEdit* edit,const QString& title){
        auto* row=new QWidget(&dialog);auto* rowLayout=new QHBoxLayout(row);rowLayout->setContentsMargins(0,0,0,0);rowLayout->addWidget(edit,1);
        auto* browse=new QPushButton(QStringLiteral("Browse…"),row);rowLayout->addWidget(browse);
        connect(browse,&QPushButton::clicked,&dialog,[&,edit,title]{const QString selected=QFileDialog::getOpenFileName(&dialog,title,edit->text());if(!selected.isEmpty())edit->setText(selected);});
        return row;
    };
    QLabel status(&dialog);status.setWordWrap(true);
    form->addRow(QStringLiteral("Xray executable"),makePathRow(&xrayPath,QStringLiteral("Select Xray executable")));
    form->addRow(QStringLiteral("sing-box executable"),makePathRow(&singBoxPath,QStringLiteral("Select sing-box executable")));
    form->addRow(QStringLiteral("Detected runtimes"),&status);layout->addLayout(form);
    auto* installRow=new QWidget(&dialog);auto* installLayout=new QHBoxLayout(installRow);installLayout->setContentsMargins(0,0,0,0);
    auto* installXray=new QPushButton(QStringLiteral("Install latest stable Xray…"),installRow);
    auto* installSingBox=new QPushButton(QStringLiteral("Install latest stable sing-box…"),installRow);
    installLayout->addWidget(installXray);installLayout->addWidget(installSingBox);layout->addWidget(installRow);
    const auto validate=[&](const QString& path,const QString& label){
        if(path.trimmed().isEmpty())return label+QStringLiteral(": not configured (PATH/portable lookup will be used).");
        const QFileInfo info(path.trimmed());if(!info.exists()||!info.isFile())return label+QStringLiteral(": file does not exist.");
        QProcess process;process.start(info.absoluteFilePath(),{QStringLiteral("version")});
        if(!process.waitForStarted(2000))return label+QStringLiteral(": cannot start — ")+process.errorString();
        if(!process.waitForFinished(5000)){process.kill();process.waitForFinished();return label+QStringLiteral(": version check timed out.");}
        const QString output=QString::fromLocal8Bit(process.readAllStandardOutput()+process.readAllStandardError()).trimmed();
        if(process.exitStatus()!=QProcess::NormalExit||process.exitCode()!=0)return label+QStringLiteral(": version check failed — ")+output;
        return label+QStringLiteral(": OK — ")+output;
    };
    const auto detect=[&]{
        const QString appDirectory=QCoreApplication::applicationDirPath();
        const QString xrayCandidate=xrayPath.text().trimmed().isEmpty()?XrayAdapter().findExecutable(appDirectory):xrayPath.text();
        const QString singBoxCandidate=singBoxPath.text().trimmed().isEmpty()?SingBoxAdapter().findExecutable(appDirectory):singBoxPath.text();
        QStringList results;results<<validate(xrayCandidate,QStringLiteral("Xray"))<<validate(singBoxCandidate,QStringLiteral("sing-box"));
        status.setText(results.join(QLatin1Char('\n')));
    };
    detect();
    const auto installManagedCore=[&](CoreType type,QLineEdit* pathEdit){
        for(const auto& instance:registry_.all()){
            if(instance.coreType==type&&instance.state!=InstanceState::Stopped&&instance.state!=InstanceState::Failed){
                QMessageBox::warning(&dialog,QStringLiteral("Core is running"),QStringLiteral("Stop all %1 Instances before updating this core.").arg(coreTypeName(type)));return;
            }
        }
        QString destination;bool portableBundleCore=false;
        const QDir applicationDirectory(QCoreApplication::applicationDirPath());
        if(QFileInfo::exists(applicationDirectory.filePath(QStringLiteral("portable.mode")))){
            destination=applicationDirectory.filePath(QStringLiteral("cores"));portableBundleCore=true;
        }else if(QFileInfo::exists(applicationDirectory.filePath(QStringLiteral("../portable.mode")))){
            destination=applicationDirectory.filePath(QStringLiteral("../cores"));portableBundleCore=true;
        }else{
            destination=QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("cores"));
        }
        destination=QDir::cleanPath(QFileInfo(destination).absoluteFilePath());
#ifdef Q_OS_WIN
        const QString executable=type==CoreType::Xray?QStringLiteral("xray.exe"):QStringLiteral("sing-box.exe");
#else
        const QString executable=type==CoreType::Xray?QStringLiteral("xray"):QStringLiteral("sing-box");
#endif
        QString version,error;
        if(!CoreReleaseManager::installLatest(&dialog,type,destination,&version,&error)){
            if(!error.contains(QStringLiteral("cancelled"),Qt::CaseInsensitive))
                QMessageBox::warning(&dialog,QStringLiteral("Core installation failed"),error);
            return;
        }
        const QString installed=QDir(destination).filePath(executable);
        const QString settingsKey=type==CoreType::Xray?QStringLiteral("cores/xrayPath"):QStringLiteral("cores/singBoxPath");
        if(portableBundleCore){
            settings.remove(settingsKey); // Let relative portable-core discovery survive folder relocation.
            pathEdit->clear();
        }else{
            settings.setValue(settingsKey,installed);
            pathEdit->setText(installed);
        }
        detect();
        QMessageBox::information(&dialog,QStringLiteral("Core installed"),QStringLiteral("%1 was installed and verified successfully.\n\n%2").arg(coreTypeName(type),version));
    };
    connect(installXray,&QPushButton::clicked,&dialog,[&]{installManagedCore(CoreType::Xray,&xrayPath);});
    connect(installSingBox,&QPushButton::clicked,&dialog,[&]{installManagedCore(CoreType::SingBox,&singBoxPath);});
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        const QString x=xrayPath.text().trimmed(),s=singBoxPath.text().trimmed();
        if(!x.isEmpty()&&!validate(x,QStringLiteral("Xray")).contains(QStringLiteral(": OK — "))){QMessageBox::warning(&dialog,QStringLiteral("Xray validation failed"),validate(x,QStringLiteral("Xray")));return;}
        if(!s.isEmpty()&&!validate(s,QStringLiteral("sing-box")).contains(QStringLiteral(": OK — "))){QMessageBox::warning(&dialog,QStringLiteral("sing-box validation failed"),validate(s,QStringLiteral("sing-box")));return;}
        if(x.isEmpty())settings.remove(QStringLiteral("cores/xrayPath"));else settings.setValue(QStringLiteral("cores/xrayPath"),QFileInfo(x).absoluteFilePath());
        if(s.isEmpty())settings.remove(QStringLiteral("cores/singBoxPath"));else settings.setValue(QStringLiteral("cores/singBoxPath"),QFileInfo(s).absoluteFilePath());
        dialog.accept();
    });
    dialog.exec();
    const QString appDirectory=QCoreApplication::applicationDirPath();
    const QString xray=XrayAdapter().findExecutable(appDirectory),singBox=SingBoxAdapter().findExecutable(appDirectory);
    if(auto* path=findChild<QLabel*>(QStringLiteral("coreXrayPath")))path->setText(xray.isEmpty()?QStringLiteral("Executable not detected"):xray);
    if(auto* path=findChild<QLabel*>(QStringLiteral("coreSingBoxPath")))path->setText(singBox.isEmpty()?QStringLiteral("Executable not detected"):singBox);
    if(auto* state=findChild<QLabel*>(QStringLiteral("coreXrayState")))state->setText(xray.isEmpty()?QStringLiteral("Not installed"):QStringLiteral("Detected"));
    if(auto* state=findChild<QLabel*>(QStringLiteral("coreSingBoxState")))state->setText(singBox.isEmpty()?QStringLiteral("Not installed"):QStringLiteral("Detected"));
}
void MainWindow::testSelectedTunnel(){
    const int row=instanceTable_->currentRow();
    if(row<0){QMessageBox::information(this,QStringLiteral("Select Instance"),QStringLiteral("Select a running Instance first."));return;}
    const QUuid id(instanceTable_->item(row,0)->data(Qt::UserRole).toString());
    const Instance* instance=registry_.find(id);
    if(!instance||instance->state!=InstanceState::Running){
        QMessageBox::information(this,QStringLiteral("Instance not running"),QStringLiteral("Start this Instance before testing its SOCKS tunnel."));return;
    }

    QSettings settings;
    QDialog dialog(this);dialog.setWindowTitle(QStringLiteral("SOCKS Tunnel and Speed Test — ")+instance->name);dialog.resize(620,300);
    auto* layout=new QVBoxLayout(&dialog);auto* form=new QFormLayout;
    QLineEdit downloadUrl(&dialog),uploadUrl(&dialog);QSpinBox uploadSize(&dialog);QLabel result(&dialog);
    downloadUrl.setText(settings.value(QStringLiteral("tests/downloadUrl"),QStringLiteral("https://speed.cloudflare.com/__down?bytes=10000000")).toString());
    uploadUrl.setText(settings.value(QStringLiteral("tests/uploadUrl"),QStringLiteral("https://speed.cloudflare.com/__up")).toString());
    uploadSize.setRange(1,20);uploadSize.setValue(settings.value(QStringLiteral("tests/uploadMiB"),2).toInt());
    form->addRow(QStringLiteral("Download test URL"),&downloadUrl);form->addRow(QStringLiteral("Upload test URL (HTTP POST)"),&uploadUrl);form->addRow(QStringLiteral("Upload payload (MiB)"),&uploadSize);
    layout->addLayout(form);result.setWordWrap(true);result.setText(QStringLiteral("Testing through 127.0.0.1:%1 (SOCKS5).").arg(instance->socksPort));layout->addWidget(&result);
    QDialogButtonBox buttons(QDialogButtonBox::Close,&dialog);layout->addWidget(&buttons);connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    QNetworkAccessManager manager(&dialog);manager.setProxy(QNetworkProxy(QNetworkProxy::Socks5Proxy,QStringLiteral("127.0.0.1"),instance->socksPort));
    connect(&dialog,&QDialog::finished,&dialog,[&]{settings.setValue(QStringLiteral("tests/downloadUrl"),downloadUrl.text());settings.setValue(QStringLiteral("tests/uploadUrl"),uploadUrl.text());settings.setValue(QStringLiteral("tests/uploadMiB"),uploadSize.value());});
    QTimer::singleShot(0,&dialog,[&]{
        const QUrl target(downloadUrl.text().trimmed());
        if(!target.isValid()||(target.scheme()!=QStringLiteral("http")&&target.scheme()!=QStringLiteral("https"))){result.setText(QStringLiteral("Invalid download URL. Use HTTP or HTTPS."));return;}
        result.setText(QStringLiteral("Checking HTTP connectivity through the selected Instance…"));
        QNetworkRequest request(target);
        auto* timer=new QElapsedTimer;timer->start();auto* reply=manager.get(request);
        QTimer::singleShot(60000,reply,[reply]{reply->abort();});
        connect(reply,&QNetworkReply::finished,&dialog,[&,reply,timer]{
            const QByteArray received=reply->readAll();const qint64 elapsed=qMax<qint64>(1,timer->elapsed());const auto error=reply->error();const QString message=reply->errorString();reply->deleteLater();delete timer;
            if(error!=QNetworkReply::NoError){result.setText(QStringLiteral("Tunnel/download failed: ")+message);return;}
            const double mbps=(received.size()*8.0)/(elapsed*1000.0);
            result.setText(QStringLiteral("SOCKS tunnel: OK\nDownload: %1 MiB in %2 ms (%3 Mbit/s)\nStarting upload test…")
                .arg(received.size()/1048576.0,0,'f',2).arg(elapsed).arg(mbps,0,'f',2));
            const QUrl uploadTarget(uploadUrl.text().trimmed());
            if(!uploadTarget.isValid()||(uploadTarget.scheme()!=QStringLiteral("http")&&uploadTarget.scheme()!=QStringLiteral("https"))){result.setText(result.text()+QStringLiteral("\nInvalid upload URL; download test succeeded."));return;}
            const QByteArray payload(uploadSize.value()*1024*1024,'C');QNetworkRequest uploadRequest(uploadTarget);
            auto* uploadTimer=new QElapsedTimer;uploadTimer->start();auto* uploadReply=manager.post(uploadRequest,payload);
            QTimer::singleShot(60000,uploadReply,[uploadReply]{uploadReply->abort();});
            connect(uploadReply,&QNetworkReply::finished,&dialog,[&,uploadReply,uploadTimer,payloadSize=payload.size()]{
                const qint64 uploadElapsed=qMax<qint64>(1,uploadTimer->elapsed());const auto uploadError=uploadReply->error();const QString uploadMessage=uploadReply->errorString();uploadReply->deleteLater();delete uploadTimer;
                if(uploadError!=QNetworkReply::NoError){result.setText(result.text()+QStringLiteral("\nUpload failed: ")+uploadMessage);return;}
                const double uploadMbps=(payloadSize*8.0)/(uploadElapsed*1000.0);
                result.setText(result.text().replace(QStringLiteral("Starting upload test…"),QStringLiteral("Upload: %1 MiB in %2 ms (%3 Mbit/s)\nBoth measurements were made through this Instance's SOCKS5 tunnel.")
                    .arg(payloadSize/1048576.0,0,'f',2).arg(uploadElapsed).arg(uploadMbps,0,'f',2)));
            });
        });
    });
    dialog.exec();
}

void MainWindow::testAllServerTunnels(const QUuid& profileId,const QUuid& serverId,const QString& mode){
    if(latencyBatchActive_||serverCoreTestActive_){statusBar()->showMessage(QStringLiteral("A server test is already running."),5000);return;}
    if(profileId.isNull()||!profileRepository_)return;
    const QList<Server> profileServers=profileRepository_->servers(profileId);
    QList<Server> servers;
    for(const auto& server:profileServers)if(server.enabled&&(serverId.isNull()||server.id==serverId))servers.append(server);
    if(servers.isEmpty()){QMessageBox::information(this,QStringLiteral("No enabled servers"),QStringLiteral("This Profile has no enabled servers to test."));return;}
    const auto ports=PortAllocator().findAvailable(registry_.all());
    if(!ports){QMessageBox::warning(this,QStringLiteral("No free ports"),QStringLiteral("Could not reserve a temporary SOCKS/HTTP port pair for batch tunnel testing."));return;}
    QSettings settings;
    const bool speedMode=mode.compare(QStringLiteral("speed"),Qt::CaseInsensitive)==0;
    const QString settingsKey=speedMode?QStringLiteral("tests/batchSpeedUrl"):QStringLiteral("tests/batchTunnelUrl");
    const QString defaultUrl=speedMode?QStringLiteral("https://speed.cloudflare.com/__down?bytes=10000000"):QStringLiteral("https://www.cloudflare.com/cdn-cgi/trace");
    bool urlAccepted=false;
    const QString testUrl=QInputDialog::getText(this,speedMode?QStringLiteral("Server download speed test"):QStringLiteral("Server real-delay test"),
        speedMode?QStringLiteral("Download test URL through each server's SOCKS5 tunnel:"):QStringLiteral("URL used to measure real HTTP RTT through each server:"),
        QLineEdit::Normal,settings.value(settingsKey,defaultUrl).toString(),&urlAccepted).trimmed();
    if(!urlAccepted)return;
    const QUrl target(testUrl);
    if(!target.isValid()||(target.scheme()!=QStringLiteral("http")&&target.scheme()!=QStringLiteral("https"))){
        QMessageBox::warning(this,QStringLiteral("Invalid test URL"),QStringLiteral("Batch tunnel test URL must use HTTP or HTTPS."));return;
    }
    settings.setValue(settingsKey,testUrl);
    for(const auto& server:servers){
        serverCoreTestStatus_.insert(server.id,speedMode?QStringLiteral("Testing download…"):QStringLiteral("Testing real delay…"));
        if(speedMode)downloadSpeedsMbps_.remove(server.id);else realLatencyMs_.remove(server.id);
    }
    serverCoreTestActive_=true;
    invalidateSelectedProfileServersCache();
    emit uiDataChanged();
    statusBar()->showMessage(QStringLiteral("%1 test running in background for %2 server(s)…")
        .arg(speedMode?QStringLiteral("Download speed"):QStringLiteral("Real HTTP delay")).arg(servers.size()),5000);

    struct BatchResult {
        QList<QVariantMap> rows;
        QStringList report;
        int passed{0};
        int failed{0};
        int completed{0};
        bool cancelled{false};
        QString fatalError;
    };
    const auto result=QSharedPointer<BatchResult>::create();
    const int socksPort=ports->socks;
    const int httpPort=ports->http;
    const QString applicationDir=QCoreApplication::applicationDirPath();
    QThread* worker=QThread::create([result,servers,profileServers,target,testUrl,speedMode,socksPort,httpPort,applicationDir]{
        QTemporaryDir temporary;
        if(!temporary.isValid()){result->fatalError=QStringLiteral("Could not create temporary test configuration storage.");return;}
        const auto record=[&](const Server& server,bool success,const QString& outcome,double metric){
            QVariantMap row;
            row.insert(QStringLiteral("serverId"),server.id.toString(QUuid::WithoutBraces));
            row.insert(QStringLiteral("mode"),speedMode?QStringLiteral("speed"):QStringLiteral("real"));
            row.insert(QStringLiteral("success"),success);
            row.insert(QStringLiteral("result"),outcome);
            row.insert(QStringLiteral("metric"),metric);
            result->rows.append(row);
            result->report.append(QStringLiteral("%1  %2 — %3").arg(success?QStringLiteral("PASS"):QStringLiteral("FAIL"),server.name,outcome));
            if(success)++result->passed;else ++result->failed;
            ++result->completed;
        };
        for(const auto& server:servers){
            if(QThread::currentThread()->isInterruptionRequested()){result->cancelled=true;break;}
            const bool chainSelection=server.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0;
            const ChainServerResolution resolution=resolveChainServers(profileServers,server);
            if(!resolution.ok()){record(server,false,QStringLiteral("INVALID: ")+resolution.error,-1);continue;}
            const QList<Server> selectedServers=resolution.servers;
            bool xrayProtocol=false,singBoxProtocol=false,unsupportedProtocol=false;
            for(const auto& hop:selectedServers){
                const QString protocol=hop.protocol.toLower();
                const bool xray=protocol==QStringLiteral("vless")||protocol==QStringLiteral("vmess")||protocol==QStringLiteral("trojan")||protocol==QStringLiteral("shadowsocks")||protocol==QStringLiteral("socks")||protocol==QStringLiteral("http");
                const bool singBox=protocol==QStringLiteral("hysteria2")||protocol==QStringLiteral("tuic")||protocol==QStringLiteral("anytls")||protocol==QStringLiteral("naive")||protocol==QStringLiteral("wireguard");
                if(xray)xrayProtocol=true;else if(singBox)singBoxProtocol=true;else unsupportedProtocol=true;
            }
            if(unsupportedProtocol||(xrayProtocol&&singBoxProtocol)||(!xrayProtocol&&!singBoxProtocol)){
                record(server,false,QStringLiteral("INVALID: unsupported or mixed Core protocols in this route"),-1);continue;
            }
            const bool useSingBox=singBoxProtocol;
            Instance probe;probe.name=QStringLiteral("CoreDeck batch tunnel test");probe.coreType=useSingBox?CoreType::SingBox:CoreType::Xray;
            probe.socksPort=socksPort;probe.httpPort=httpPort;probe.profileId=server.profileId;probe.serverId=server.id;
            if(chainSelection)for(const auto& hop:selectedServers)probe.chainServerIds.append(hop.id);
            const QString configPath=temporary.filePath(useSingBox?QStringLiteral("probe.singbox.json"):QStringLiteral("probe.xray.json"));
            QByteArray configBytes;QString executable;QStringList arguments;
            if(useSingBox){
                const QString testApiSecret=QUuid::createUuid().toString(QUuid::WithoutBraces)+QUuid::createUuid().toString(QUuid::WithoutBraces);
                const auto built=SingBoxConfigBuilder().build(probe,selectedServers,testApiSecret);
                if(!built.ok){record(server,false,QStringLiteral("INVALID: ")+built.error,-1);continue;}
                configBytes=built.document.toJson(QJsonDocument::Indented);
                const SingBoxAdapter adapter;executable=adapter.findExecutable(applicationDir);arguments=adapter.argumentsForConfig(configPath);
            }else{
                const auto built=XrayConfigBuilder().build(probe,selectedServers);
                if(!built.ok){record(server,false,QStringLiteral("INVALID: ")+built.error,-1);continue;}
                configBytes=built.document.toJson(QJsonDocument::Indented);
                const XrayAdapter adapter;executable=adapter.findExecutable(applicationDir);arguments=adapter.argumentsForConfig(configPath);
            }
            if(executable.isEmpty()){record(server,false,QStringLiteral("CORE MISSING: required %1 executable not found").arg(singBoxProtocol?QStringLiteral("sing-box"):QStringLiteral("Xray")),-1);continue;}
            QFile configFile(configPath);
            if(!configFile.open(QIODevice::WriteOnly)||configFile.write(configBytes)!=configBytes.size()){
                record(server,false,QStringLiteral("TEST ERROR: cannot write temporary config: %1").arg(configFile.errorString()),-1);continue;
            }
            configFile.close();
            QProcess core;core.setProcessChannelMode(QProcess::MergedChannels);
            QByteArray coreLogTail;
            const auto drainCoreLog=[&]{
                coreLogTail.append(core.readAllStandardOutput());
                constexpr qsizetype maxCoreLogTailBytes=16*1024;
                if(coreLogTail.size()>maxCoreLogTailBytes)coreLogTail.remove(0,coreLogTail.size()-maxCoreLogTailBytes);
            };
            core.start(executable,arguments);
            if(!core.waitForStarted(3000)){record(server,false,QStringLiteral("CORE START FAILED: %1").arg(core.errorString()),-1);continue;}
            bool ready=false;QTcpSocket socket;QElapsedTimer startup;startup.start();
            while(startup.elapsed()<10000&&!QThread::currentThread()->isInterruptionRequested()){
                if(core.state()!=QProcess::Running)break;
                socket.connectToHost(QHostAddress::LocalHost,socksPort);
                if(socket.waitForConnected(200)){ready=true;socket.disconnectFromHost();break;}
                socket.abort();drainCoreLog();QThread::msleep(80);
            }
            drainCoreLog();
            QString outcome;
            bool requestSucceeded=false;
            double metric=-1;
            if(!ready){
                outcome=QThread::currentThread()->isInterruptionRequested()?QStringLiteral("cancelled"):QStringLiteral("SOCKS inbound did not become ready");
            }else{
                QNetworkAccessManager manager;
                manager.setProxy(QNetworkProxy(QNetworkProxy::Socks5Proxy,QStringLiteral("127.0.0.1"),socksPort));
                QNetworkRequest request(target);request.setRawHeader("User-Agent","CoreDeck-Tunnel-Test/1.0");
                QElapsedTimer requestTimer;requestTimer.start();
                QNetworkReply* reply=manager.get(request);
                qint64 receivedBytes=0;
                QObject::connect(reply,&QIODevice::readyRead,&manager,[reply,&receivedBytes]{receivedBytes+=reply->readAll().size();});
                QEventLoop loop;QTimer timeout;QTimer interruptionPoll;
                timeout.setSingleShot(true);
                QObject::connect(reply,&QNetworkReply::finished,&loop,&QEventLoop::quit);
                QObject::connect(&timeout,&QTimer::timeout,reply,&QNetworkReply::abort);
                QObject::connect(&interruptionPoll,&QTimer::timeout,&loop,[reply]{if(QThread::currentThread()->isInterruptionRequested())reply->abort();});
                timeout.start(15000);interruptionPoll.start(100);loop.exec();timeout.stop();interruptionPoll.stop();
                receivedBytes+=reply->readAll().size();
                const int httpStatus=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                const QString networkMessage=reply->errorString();
                const qint64 requestElapsed=qMax<qint64>(1,requestTimer.elapsed());
                reply->deleteLater();
                if(httpStatus>=200&&httpStatus<300){
                    requestSucceeded=true;
                    if(speedMode){metric=(receivedBytes*8.0)/(requestElapsed*1000.0);outcome=QStringLiteral("%1 Mbit/s download (%2 bytes / %3 ms)").arg(metric,0,'f',2).arg(receivedBytes).arg(requestElapsed);}
                    else{metric=static_cast<double>(requestElapsed);outcome=QStringLiteral("Real HTTP RTT: %1 ms (HTTP %2)").arg(requestElapsed).arg(httpStatus);}
                }else outcome=QStringLiteral("REQUEST FAILED (HTTP status %1): %2").arg(httpStatus).arg(networkMessage);
            }
            if(core.state()!=QProcess::NotRunning){core.terminate();if(!core.waitForFinished(1500)){core.kill();core.waitForFinished(1500);}}
            drainCoreLog();
            if(!requestSucceeded&&!coreLogTail.isEmpty())outcome+=QStringLiteral("\n")+QString::fromLocal8Bit(coreLogTail).trimmed().right(300);
            record(server,requestSucceeded,outcome,metric);
        }
        result->cancelled=result->cancelled||QThread::currentThread()->isInterruptionRequested();
    });
    serverTestThread_=worker;worker->setParent(this);
    connect(worker,&QThread::finished,this,[this,worker,result,servers,speedMode,testUrl]{
        serverTestThread_=nullptr;
        for(const auto& server:servers)serverCoreTestStatus_.remove(server.id);
        for(const auto& row:result->rows){
            const QUuid id(row.value(QStringLiteral("serverId")).toString());
            const QString testMode=row.value(QStringLiteral("mode")).toString();
            const bool success=row.value(QStringLiteral("success")).toBool();
            const QString outcome=row.value(QStringLiteral("result")).toString();
            const double metric=row.value(QStringLiteral("metric")).toDouble();
            if(profileRepository_)profileRepository_->saveServerTestResult(id,testMode,success,outcome,metric);
            serverLastTestedAt_.insert(id,QDateTime::currentDateTimeUtc());
            if(testMode==QStringLiteral("speed")){if(success)downloadSpeedsMbps_.insert(id,metric);else downloadSpeedsMbps_.remove(id);}
            else{if(success)realLatencyMs_.insert(id,static_cast<qint64>(metric));else realLatencyMs_.remove(id);}
        }
        serverCoreTestActive_=false;invalidateSelectedProfileServersCache();emit uiDataChanged();
        if(!result->fatalError.isEmpty())QMessageBox::critical(this,QStringLiteral("Server test failed"),result->fatalError);
        else{
            QStringList report=result->report;
            report.prepend(QStringLiteral("%1: %2 passed, %3 failed, %4 of %5 checked.\nURL: %6")
                .arg(speedMode?QStringLiteral("Download speed test"):QStringLiteral("Real HTTP delay test"))
                .arg(result->passed).arg(result->failed).arg(result->completed).arg(servers.size()).arg(testUrl));
            if(result->cancelled)report.append(QStringLiteral("Cancelled after %1 of %2 servers.").arg(result->completed).arg(servers.size()));
            QDialog dialog(this);dialog.setWindowTitle(QStringLiteral("Batch tunnel test results"));dialog.resize(760,560);
            auto* layout=new QVBoxLayout(&dialog);auto* output=new QPlainTextEdit(&dialog);output->setReadOnly(true);output->setPlainText(report.join(QLatin1Char('\n')));layout->addWidget(output);
            auto* buttons=new QDialogButtonBox(QDialogButtonBox::Close,&dialog);auto* copy=buttons->addButton(QStringLiteral("Copy report"),QDialogButtonBox::ActionRole);layout->addWidget(buttons);
            connect(copy,&QPushButton::clicked,&dialog,[output]{QApplication::clipboard()->setText(output->toPlainText());});
            connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);dialog.exec();
        }
        statusBar()->showMessage(QStringLiteral("Server test batch finished · %1/%2 completed").arg(result->completed).arg(servers.size()),10000);
        worker->deleteLater();
    });
    worker->start();
}
void MainWindow::testSelectedLatency(){
    const QUuid profileId=activeProfileId();if(profileId.isNull()){QMessageBox::information(this,QStringLiteral("Select Profile"),QStringLiteral("Open a Profile and select a server first."));return;}
    auto* table=profileTables_.value(profileId.toString(QUuid::WithoutBraces),nullptr);if(!table||table->currentRow()<0){QMessageBox::information(this,QStringLiteral("Select Server"),QStringLiteral("Select a server row first."));return;}
    const QUuid serverId(table->item(table->currentRow(),0)->data(Qt::UserRole).toString());testServerLatency(profileId,serverId);
}
void MainWindow::testServerLatency(const QUuid& profileId,const QUuid& serverId){
    if(latencyBatchActive_||serverCoreTestActive_){statusBar()->showMessage(QStringLiteral("A server test is already running."),5000);return;}
    if(!profileRepository_||profileId.isNull()||serverId.isNull())return;
    const auto servers=profileRepository_->servers(profileId);
    const auto it=std::find_if(servers.cbegin(),servers.cend(),[&](const Server& server){return server.id==serverId;});
    if(it==servers.cend())return;
    if(it->protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0){
        statusBar()->showMessage(QStringLiteral("A Chain is a logical multi-hop route; test its component servers instead."),7000);return;
    }
    latencyQueue_.clear();
    for(auto* probe:latencyActiveProbes_)if(probe){probe->deleteLater();}
    latencyActiveProbes_.clear();
    latencyQueue_.enqueue(*it);
    latencyProfileId_=profileId;
    latencyTotal_=1;latencyCompleted_=0;latencyBatchActive_=true;
    tcpLatencyMs_.remove(serverId);
    latencyResults_.insert(serverId,QStringLiteral("Queued…"));
    invalidateSelectedProfileServersCache();emit uiDataChanged();
    runNextServerLatency();
}
void MainWindow::testAllServerLatencies(const QUuid& profileId){
    if(latencyBatchActive_||serverCoreTestActive_){statusBar()->showMessage(QStringLiteral("A server test is already running."),5000);return;}
    if(!profileRepository_||profileId.isNull())return;
    latencyQueue_.clear();
    for(auto* probe:latencyActiveProbes_)if(probe){probe->deleteLater();}
    latencyActiveProbes_.clear();
    const auto servers=profileRepository_->servers(profileId);
    for(const auto& server:servers){
        if(!server.enabled||server.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0)continue;
        latencyQueue_.enqueue(server);
        tcpLatencyMs_.remove(server.id);
        latencyResults_.insert(server.id,QStringLiteral("Queued…"));
    }
    invalidateSelectedProfileServersCache();emit uiDataChanged();
    if(latencyQueue_.isEmpty()){QMessageBox::information(this,QStringLiteral("No servers to test"),QStringLiteral("This Profile has no enabled servers."));return;}
    latencyProfileId_=profileId;latencyTotal_=latencyQueue_.size();latencyCompleted_=0;latencyBatchActive_=true;
    statusBar()->showMessage(QStringLiteral("Starting parallel TCP connect tests for %1 servers…").arg(latencyTotal_),5000);
    runNextServerLatency();
}
void MainWindow::invalidateSelectedProfileServersCache(){selectedProfileServersCacheValid_=false;}
void MainWindow::scheduleServerUiRefresh(){
    invalidateSelectedProfileServersCache();
    if(serverUiRefreshPending_)return;
    serverUiRefreshPending_=true;
    QTimer::singleShot(80,this,[this]{serverUiRefreshPending_=false;emit uiDataChanged();});
}
void MainWindow::runNextServerLatency(){
    if(!latencyBatchActive_)return;
    constexpr int maxConcurrentTcpTests=32;
    while(!latencyQueue_.isEmpty()&&latencyActiveProbes_.size()<maxConcurrentTcpTests){
        const Server server=latencyQueue_.dequeue();
        auto* probe=new LatencyProbe(this);
        latencyActiveProbes_.insert(probe);
        latencyResults_.insert(server.id,QStringLiteral("Testing…"));
        auto* table=profileTables_.value(latencyProfileId_.toString(QUuid::WithoutBraces),nullptr);
        if(table){
            for(int row=0;row<table->rowCount();++row){
                auto* idItem=table->item(row,0);
                if(idItem&&QUuid(idItem->data(Qt::UserRole).toString())==server.id){
                    table->setItem(row,5,new QTableWidgetItem(QStringLiteral("Testing…")));
                    break;
                }
            }
        }
        statusBar()->showMessage(QStringLiteral("TCP testing · %1 active · %2 remaining")
            .arg(latencyActiveProbes_.size()).arg(latencyQueue_.size()),3000);
        connect(probe,&LatencyProbe::finished,this,[this,probe,server](bool success,qint64 elapsed,const QString& error){
            latencyActiveProbes_.remove(probe);
            serverLastTestedAt_.insert(server.id,QDateTime::currentDateTimeUtc());
            if(success){
                tcpLatencyMs_.insert(server.id,elapsed);
                latencyResults_.insert(server.id,QStringLiteral("%1 ms").arg(elapsed));
            }else{
                tcpLatencyMs_.remove(server.id);
                latencyResults_.insert(server.id,QStringLiteral("Timeout"));
            }
            if(profileRepository_) profileRepository_->saveServerTestResult(server.id,QStringLiteral("tcp"),success,latencyResults_.value(server.id),success?static_cast<double>(elapsed):-1.0);
            ++latencyCompleted_;
            scheduleServerUiRefresh();
            const auto profileKey=latencyProfileId_.toString(QUuid::WithoutBraces);
            auto* currentTable=profileTables_.value(profileKey,nullptr);
            if(currentTable){
                for(int row=0;row<currentTable->rowCount();++row){
                    auto* idItem=currentTable->item(row,0);
                    if(idItem&&QUuid(idItem->data(Qt::UserRole).toString())==server.id){
                        currentTable->setItem(row,5,new QTableWidgetItem(success
                            ?QStringLiteral("%1 ms").arg(elapsed)
                            :QStringLiteral("Timeout")));
                        break;
                    }
                }
            }
            probe->deleteLater();
            if(latencyQueue_.isEmpty()&&latencyActiveProbes_.isEmpty()){
                latencyBatchActive_=false;
                statusBar()->showMessage(QStringLiteral("TCP tests complete · %1/%2 finished")
                    .arg(latencyCompleted_).arg(latencyTotal_),10000);
                scheduleServerUiRefresh();
                return;
            }
            QTimer::singleShot(0,this,[this]{runNextServerLatency();});
        });
        probe->start(server.address,server.port,2000);
    }
    if(latencyQueue_.isEmpty()&&latencyActiveProbes_.isEmpty()){
        latencyBatchActive_=false;
        statusBar()->showMessage(QStringLiteral("TCP tests complete · %1/%2 finished")
            .arg(latencyCompleted_).arg(latencyTotal_),10000);
        scheduleServerUiRefresh();
    }
}
void MainWindow::viewSelectedInstanceLogs(){
    if(!instanceTable_||!logsViewer_||!logsInstanceSelector_)return;
    const int row=instanceTable_->currentRow();
    if(row>=0&&instanceTable_->item(row,0)){
        const QString id=instanceTable_->item(row,0)->data(Qt::UserRole).toString();
        const int index=logsInstanceSelector_->findData(id);
        if(index>=0)logsInstanceSelector_->setCurrentIndex(index);
    }
    const QUuid id(logsInstanceSelector_->currentData().toString());
    if(id.isNull()){logsViewer_->setPlainText(QStringLiteral("No Instance is available."));workspaceTabs_->setCurrentIndex(6);return;}
    const QString path=StoragePaths::instanceDirectory(id)+QStringLiteral("/core.log");
    QFile file(path);
    if(file.open(QIODevice::ReadOnly|QIODevice::Text)){
        const QByteArray bytes=file.readAll();
        logsViewer_->setPlainText(QString::fromUtf8(bytes.right(2*1024*1024)));
    }else logsViewer_->setPlainText(QStringLiteral("No log output has been recorded for this Instance yet."));
    auto cursor=logsViewer_->textCursor();cursor.movePosition(QTextCursor::End);logsViewer_->setTextCursor(cursor);
    workspaceTabs_->setCurrentIndex(6);
}

} // namespace coredeck

namespace coredeck {
QVariantList MainWindow::dashboardInstances() const {
    QVariantList result;
    const auto all = registry_.all();
    const auto allProfiles = profileRepository_ ? profileRepository_->profiles() : QList<Profile>{};
    for (const auto& instance : all) {
        QString profileName = QStringLiteral("No Profile assigned");
        for (const auto& profile : allProfiles)
            if (profile.id == instance.profileId) { profileName = profile.name; break; }
        QString serverName = QStringLiteral("No server selected");
        QString serverAddress;
        QString serverProtocol;
        quint16 serverPort = 0;
        QString chainDescription = QStringLiteral("Direct");
        if (profileRepository_ && !instance.profileId.isNull()) {
            const auto servers = profileRepository_->servers(instance.profileId);
            for (const auto& server : servers) {
                if (server.id != instance.serverId) continue;
                serverName = server.name;
                serverAddress = server.address;
                serverProtocol = server.protocol;
                serverPort = server.port;
                const QJsonObject settings = QJsonDocument::fromJson(server.settingsJson.toUtf8()).object();
                const QJsonArray dialerIds = settings.value(QStringLiteral("dialerServerIds")).toArray();
                if (server.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0) {
                    const QJsonArray hops = settings.value(QStringLiteral("serverIds")).toArray();
                    chainDescription = QStringLiteral("Proxy Chain · %1 hops").arg(hops.size());
                } else if (!dialerIds.isEmpty()) {
                    QStringList names;
                    for (const auto& value : dialerIds) {
                        const QUuid hopId(value.toString());
                        for (const auto& hop : servers) if (hop.id == hopId) { names.append(hop.name); break; }
                    }
                    chainDescription = names.isEmpty() ? QStringLiteral("Dial-through route") : names.join(QStringLiteral(" → "));
                }
                break;
            }
            if (!instance.chainServerIds.isEmpty()) {
                chainDescription = QStringLiteral("Proxy Chain · %1 hops").arg(instance.chainServerIds.size());
                serverName = chainDescription;
                serverProtocol = QStringLiteral("chain");
            }
        }
        QVariantMap item;
        item.insert(QStringLiteral("id"), instance.id.toString(QUuid::WithoutBraces));
        item.insert(QStringLiteral("name"), instance.name);
        item.insert(QStringLiteral("core"), coreTypeName(instance.coreType));
        item.insert(QStringLiteral("state"), instanceStateName(instance.state));
        item.insert(QStringLiteral("running"), instance.state == InstanceState::Running);
        item.insert(QStringLiteral("profile"), profileName);
        item.insert(QStringLiteral("profileId"), instance.profileId.toString(QUuid::WithoutBraces));
        item.insert(QStringLiteral("serverId"), instance.serverId.toString(QUuid::WithoutBraces));
        item.insert(QStringLiteral("server"), serverName);
        item.insert(QStringLiteral("serverAddress"), serverAddress);
        item.insert(QStringLiteral("serverProtocol"), serverProtocol);
        item.insert(QStringLiteral("serverPort"), serverPort);
        item.insert(QStringLiteral("chain"), chainDescription);
        item.insert(QStringLiteral("socksPort"), instance.socksPort);
        item.insert(QStringLiteral("httpPort"), instance.httpPort);
        item.insert(QStringLiteral("autoStart"), instance.autoStart);
        const auto rates = trafficRates_.value(instance.id);
        const auto totals = trafficCounters_.value(instance.id);
        item.insert(QStringLiteral("uploadRate"), QVariant::fromValue(rates.first));
        item.insert(QStringLiteral("downloadRate"), QVariant::fromValue(rates.second));
        item.insert(QStringLiteral("uploadedBytes"), QVariant::fromValue(totals.first));
        item.insert(QStringLiteral("downloadedBytes"), QVariant::fromValue(totals.second));
        QString uptime = QStringLiteral("—");
        if (instance.state == InstanceState::Running && runtimeStartedAt_.contains(instance.id)) {
            const qint64 seconds = qMax<qint64>(0, runtimeStartedAt_.value(instance.id).secsTo(QDateTime::currentDateTimeUtc()));
            uptime = QStringLiteral("%1:%2:%3")
                .arg(seconds / 3600, 2, 10, QLatin1Char('0'))
                .arg((seconds % 3600) / 60, 2, 10, QLatin1Char('0'))
                .arg(seconds % 60, 2, 10, QLatin1Char('0'));
        }
        item.insert(QStringLiteral("uptime"), uptime);
        const QVariantMap test = instanceTestResults_.value(instance.id);
        item.insert(QStringLiteral("testStatus"), test.value(QStringLiteral("status")).toString());
        item.insert(QStringLiteral("testMessage"), test.value(QStringLiteral("message")).toString());
        item.insert(QStringLiteral("downloadMbps"), test.value(QStringLiteral("downloadMbps")));
        item.insert(QStringLiteral("uploadMbps"), test.value(QStringLiteral("uploadMbps")));
        result.append(item);
    }
    return result;
}
QVariantMap MainWindow::serverEditorData(const QString& profileValue, const QString& serverValue) const {
    QVariantMap result;
    if (!profileRepository_) return result;
    const QUuid profileId(profileValue), serverId(serverValue);
    for (const auto& server : profileRepository_->servers(profileId)) if (server.id == serverId) {
        result.insert(QStringLiteral("id"), server.id.toString(QUuid::WithoutBraces));
        result.insert(QStringLiteral("name"), server.name);
        result.insert(QStringLiteral("protocol"), server.protocol);
        result.insert(QStringLiteral("address"), server.address);
        result.insert(QStringLiteral("port"), server.port);
        result.insert(QStringLiteral("settingsJson"), server.settingsJson);
        if (server.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0) {
            const auto chainSettings = QJsonDocument::fromJson(server.settingsJson.toUtf8()).object();
            QVariantList hopIds;
            for (const auto& value : chainSettings.value(QStringLiteral("serverIds")).toArray())
                if (value.isString()) hopIds.append(value.toString());
            result.insert(QStringLiteral("serverIds"), hopIds);
        }
        return result;
    }
    return result;
}
bool MainWindow::saveServerFromUi(const QString& name, const QString& protocolValue, const QString& address, int port, const QString& settingsJson, const QString& serverValue) {
    const QUuid profileId = qmlSelectedProfileId_;
    const QString protocol = protocolValue.trimmed().toLower();
    const QString serverName = name.trimmed();
    const QString host = address.trimmed();
    if (!profileRepository_ || profileId.isNull()) {
        QMessageBox::information(this, QStringLiteral("Select Profile"), QStringLiteral("Open a Profile before adding a server."));
        return false;
    }
    static const QSet<QString> supported{QStringLiteral("vless"),QStringLiteral("vmess"),QStringLiteral("trojan"),QStringLiteral("shadowsocks"),QStringLiteral("socks"),QStringLiteral("http"),QStringLiteral("wireguard"),QStringLiteral("hysteria2"),QStringLiteral("tuic"),QStringLiteral("shadowtls"),QStringLiteral("ssh")};
    if (!supported.contains(protocol) || serverName.isEmpty() || host.isEmpty() || port < 1 || port > 65535) {
        QMessageBox::warning(this, QStringLiteral("Invalid server"), QStringLiteral("Choose a supported protocol and enter a name, server address and valid port."));
        return false;
    }
    QJsonParseError parseError;
    const auto settingsDocument = QJsonDocument::fromJson(settingsJson.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !settingsDocument.isObject()) {
        QMessageBox::warning(this, QStringLiteral("Invalid protocol settings"), QStringLiteral("Protocol settings must be a valid JSON object: ") + parseError.errorString());
        return false;
    }
    const QJsonObject settings = settingsDocument.object();
    const auto textValue = [&settings](const QString& key) { return settings.value(key).toString().trimmed(); };
    const auto missing = [&textValue](const QString& key) { return textValue(key).isEmpty(); };
    if (protocol == QStringLiteral("vless") && QUuid::fromString(textValue(QStringLiteral("user"))).isNull()) {
        QMessageBox::warning(this, QStringLiteral("Invalid VLESS ID"), QStringLiteral("The VLESS user field must contain a valid UUID.")); return false;
    }
    if (protocol == QStringLiteral("vmess") && QUuid::fromString(textValue(QStringLiteral("id"))).isNull()) {
        QMessageBox::warning(this, QStringLiteral("Invalid VMess ID"), QStringLiteral("The VMess id field must contain a valid UUID.")); return false;
    }
    if ((protocol == QStringLiteral("trojan") || protocol == QStringLiteral("shadowsocks") || protocol == QStringLiteral("hysteria2")) && missing(QStringLiteral("password"))) {
        QMessageBox::warning(this, QStringLiteral("Missing credentials"), QStringLiteral("This protocol requires a password.")); return false;
    }
    if (protocol == QStringLiteral("tuic") && (QUuid::fromString(textValue(QStringLiteral("uuid"))).isNull() || missing(QStringLiteral("password")))) {
        QMessageBox::warning(this, QStringLiteral("Incomplete TUIC credentials"), QStringLiteral("TUIC requires a valid UUID and password.")); return false;
    }
    if (protocol == QStringLiteral("shadowtls") && (missing(QStringLiteral("shadowtlsPassword")) || missing(QStringLiteral("innerPassword")))) {
        QMessageBox::warning(this, QStringLiteral("Incomplete ShadowTLS credentials"), QStringLiteral("ShadowTLS requires its own password and the inner Shadowsocks password.")); return false;
    }
    if (protocol == QStringLiteral("ssh") && (missing(QStringLiteral("sshUser")) || (missing(QStringLiteral("sshPassword")) && missing(QStringLiteral("sshPrivateKeyPath"))))) {
        QMessageBox::warning(this, QStringLiteral("Incomplete SSH credentials"), QStringLiteral("SSH requires a user and either a password or a private key path.")); return false;
    }
    if (protocol == QStringLiteral("wireguard") && (missing(QStringLiteral("privateKey")) || missing(QStringLiteral("peerPublicKey")) || missing(QStringLiteral("localAddress")))) {
        QMessageBox::warning(this, QStringLiteral("Incomplete WireGuard settings"), QStringLiteral("WireGuard requires a private key, peer public key and local interface address.")); return false;
    }
    Server server;
    const QUuid editingId(serverValue);
    if (!editingId.isNull()) {
        const auto existing = profileRepository_->servers(profileId);
        const auto found = std::find_if(existing.cbegin(), existing.cend(), [&](const Server& candidate) { return candidate.id == editingId; });
        if (found == existing.cend() || found->protocol == QStringLiteral("chain") || !found->subscriptionId.isNull()) {
            QMessageBox::warning(this, QStringLiteral("Cannot edit server"), QStringLiteral("This server is missing, a Proxy Chain, or managed by a subscription."));
            return false;
        }
        server = *found;
    }
    server.profileId = profileId;
    server.name = serverName;
    server.protocol = protocol;
    server.address = host;
    server.port = static_cast<quint16>(port);
    server.settingsJson = QString::fromUtf8(settingsDocument.toJson(QJsonDocument::Compact));
    if (settings.contains(QStringLiteral("dialerServerIds"))) {
        QList<Server> candidates = profileRepository_->servers(profileId);
        candidates.erase(std::remove_if(candidates.begin(), candidates.end(),
            [&](const Server& candidate) { return candidate.id == server.id; }), candidates.end());
        candidates.append(server);
        const auto resolution = resolveChainServers(candidates, server);
        if (!resolution.ok()) {
            QMessageBox::warning(this, QStringLiteral("Invalid dial-through route"), resolution.error);
            return false;
        }
    }
    if (!profileRepository_->saveServer(server)) {
        QMessageBox::warning(this, QStringLiteral("Cannot save server"), profileRepository_->lastError());
        return false;
    }
    appendCoreDeckEvent(QStringLiteral("Server '%1' %2 in Profile").arg(serverName, editingId.isNull() ? QStringLiteral("added") : QStringLiteral("updated")));
    refreshProfileServers(profileId);
    refreshInstances();
    emit uiDataChanged();
    return true;
}
QVariantList MainWindow::selectedPinnedServers() const {
    QVariantList result;
    if (!profileRepository_ || qmlSelectedProfileId_.isNull()) return result;
    auto servers = profileRepository_->servers(qmlSelectedProfileId_);
    servers.erase(std::remove_if(servers.begin(), servers.end(), [](const Server& server) { return !server.pinned; }), servers.end());
    std::stable_sort(servers.begin(), servers.end(), [](const Server& left, const Server& right) { return left.pinnedOrder < right.pinnedOrder; });
    for (const auto& server : servers) {
        QVariantMap item;
        item.insert(QStringLiteral("id"), server.id.toString(QUuid::WithoutBraces));
        item.insert(QStringLiteral("name"), server.name);
        item.insert(QStringLiteral("protocol"), server.protocol.toUpper());
        result.append(item);
    }
    return result;
}
QString MainWindow::recentEvents() const {
    return dashboardRecentEvents_ ? dashboardRecentEvents_->toPlainText() : QString();
}
QVariantMap MainWindow::appSettings() const {
    const QSettings settings;
    const int defaultCore = settings.value(QStringLiteral("cores/defaultType"), static_cast<int>(CoreType::Xray)).toInt();
    QVariantMap customTokens;
    QJsonParseError tokenError;
    const QJsonDocument tokenDocument = QJsonDocument::fromJson(settings.value(QStringLiteral("ui/customTokens")).toByteArray(), &tokenError);
    if (tokenError.error == QJsonParseError::NoError && tokenDocument.isObject())
        customTokens = tokenDocument.object().toVariantMap();
    return {
        {QStringLiteral("confirmStopAll"), settings.value(QStringLiteral("general/confirmStopAll"), true).toBool()},
        {QStringLiteral("confirmDestructive"), settings.value(QStringLiteral("general/confirmDestructive"), true).toBool()},
        {QStringLiteral("defaultCore"), defaultCore == static_cast<int>(CoreType::SingBox) ? QStringLiteral("sing-box") : QStringLiteral("xray")},
        {QStringLiteral("dataPath"), StoragePaths::dataDirectory()},
        {QStringLiteral("version"), QCoreApplication::applicationVersion().isEmpty() ? QStringLiteral("Unknown") : QCoreApplication::applicationVersion()},
        {QStringLiteral("density"), settings.value(QStringLiteral("ui/density"), QStringLiteral("comfortable")).toString()},
        {QStringLiteral("uiFont"), settings.value(QStringLiteral("ui/font"), QStringLiteral("system")).toString()},
        {QStringLiteral("codeFont"), settings.value(QStringLiteral("ui/codeFont"), QStringLiteral("JetBrains Mono")).toString()},
        {QStringLiteral("cornerRadius"), settings.value(QStringLiteral("ui/cornerRadius"), 12).toInt()},
        {QStringLiteral("uiScale"), settings.value(QStringLiteral("ui/scale"), 100).toInt()},
        {QStringLiteral("customTokens"), customTokens}
    };
}
void MainWindow::setGeneralPreferenceFromUi(const QString& keyValue, bool value) {
    const QString key = keyValue.trimmed();
    if (key != QStringLiteral("confirmStopAll") && key != QStringLiteral("confirmDestructive")) return;
    QSettings settings;
    settings.setValue(QStringLiteral("general/") + key, value);
    emit uiDataChanged();
}
void MainWindow::setDefaultCoreFromUi(const QString& coreValue) {
    const QString core = coreValue.trimmed().toLower();
    if (core != QStringLiteral("xray") && core != QStringLiteral("sing-box")) return;
    QSettings settings;
    settings.setValue(QStringLiteral("cores/defaultType"), core == QStringLiteral("sing-box") ? static_cast<int>(CoreType::SingBox) : static_cast<int>(CoreType::Xray));
    emit uiDataChanged();
}
bool MainWindow::setAppearancePreferenceFromUi(const QString& keyValue, const QVariant& value) {
    const QString key = keyValue.trimmed();
    QSettings settings;
    if (key == QStringLiteral("density")) {
        const QString density = value.toString().trimmed().toLower();
        if (density != QStringLiteral("compact") && density != QStringLiteral("comfortable") && density != QStringLiteral("spacious")) return false;
        settings.setValue(QStringLiteral("ui/density"), density);
    } else if (key == QStringLiteral("uiFont")) {
        const QString font = value.toString().trimmed();
        if (font != QStringLiteral("system") && font != QStringLiteral("Inter") && font != QStringLiteral("Vazirmatn")) return false;
        settings.setValue(QStringLiteral("ui/font"), font);
        QFont appFont = QApplication::font();
        appFont.setFamily(font == QStringLiteral("system") ? QFontDatabase::systemFont(QFontDatabase::GeneralFont).family() : font);
        QApplication::setFont(appFont);
    } else if (key == QStringLiteral("codeFont")) {
        const QString font = value.toString().trimmed();
        if (font != QStringLiteral("JetBrains Mono") && font != QStringLiteral("Monospace")) return false;
        settings.setValue(QStringLiteral("ui/codeFont"), font);
    } else if (key == QStringLiteral("cornerRadius")) {
        bool ok = false;
        const int radius = value.toInt(&ok);
        if (!ok || radius < 0 || radius > 20) return false;
        settings.setValue(QStringLiteral("ui/cornerRadius"), radius);
    } else if (key == QStringLiteral("uiScale")) {
        bool ok = false;
        const int scale = value.toInt(&ok);
        if (!ok || scale < 80 || scale > 140 || scale % 5 != 0) return false;
        settings.setValue(QStringLiteral("ui/scale"), scale);
    } else {
        return false;
    }
    emit uiDataChanged();
    return true;
}

void MainWindow::openReleasesFromUi() {
    QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/majid1605/CoreDeck/releases")));
}
void MainWindow::openDnsRoutingFromUi() { emit uiDataChanged(); }
QVariantMap MainWindow::instanceDnsRoutingData(const QString& value) const {
    QVariantMap result;
    const Instance* instance = registry_.find(QUuid(value));
    if (!instance) return result;
    result.insert(QStringLiteral("id"), instance->id.toString(QUuid::WithoutBraces));
    result.insert(QStringLiteral("name"), instance->name);
    result.insert(QStringLiteral("dnsJson"), instance->dnsJson.isEmpty() ? QStringLiteral("{}") : instance->dnsJson);
    result.insert(QStringLiteral("routingJson"), instance->routingRulesJson.isEmpty() ? QStringLiteral("[]") : instance->routingRulesJson);
    return result;
}
bool MainWindow::saveDnsRoutingFromUi(const QString& value, const QString& dnsJson, const QString& routingJson) {
    const QUuid id(value);
    const Instance* current = registry_.find(id);
    if (!current || !repository_) return false;
    QJsonParseError dnsError, routingError;
    const auto dns = QJsonDocument::fromJson(dnsJson.toUtf8(), &dnsError);
    const auto routing = QJsonDocument::fromJson(routingJson.toUtf8(), &routingError);
    if (dnsError.error != QJsonParseError::NoError || !dns.isObject()) {
        dnsRoutingStatus_ = QStringLiteral("DNS JSON must be a valid JSON object: ") + dnsError.errorString();
        emit uiDataChanged();
        return false;
    }
    if (routingError.error != QJsonParseError::NoError || !routing.isArray()) {
        dnsRoutingStatus_ = QStringLiteral("Routing JSON must be a valid JSON array: ") + routingError.errorString();
        emit uiDataChanged();
        return false;
    }
    Instance updated = *current;
    updated.dnsJson = QString::fromUtf8(dns.toJson(QJsonDocument::Compact));
    updated.routingRulesJson = QString::fromUtf8(routing.toJson(QJsonDocument::Compact));
    QString error;
    if (!registry_.update(updated, &error) || !repository_->save(updated)) {
        dnsRoutingStatus_ = error.isEmpty() ? repository_->lastError() : error;
        emit uiDataChanged();
        return false;
    }
    dnsRoutingStatus_ = QStringLiteral("DNS and routing saved. Restart the Instance to apply changes.");
    emit uiDataChanged();
    return true;
}
QString MainWindow::currentTheme() const {
    return QSettings().value(QStringLiteral("ui/theme"), QStringLiteral("graphite")).toString();
}
QString MainWindow::currentAccent() const {
    return QSettings().value(QStringLiteral("ui/accent"), QStringLiteral("blue")).toString();
}
bool MainWindow::systemPrefersLight() const {
    return QApplication::style()->standardPalette().color(QPalette::Window).lightnessF() > 0.5;
}
void MainWindow::setAccentFromUi(const QString& accentValue) {
    const QString accent = accentValue.trimmed().toLower();
    static const QSet<QString> supported{QStringLiteral("blue"),QStringLiteral("teal"),QStringLiteral("violet"),QStringLiteral("amber"),QStringLiteral("rose")};
    if (!supported.contains(accent)) return;
    QSettings settings;
    settings.setValue(QStringLiteral("ui/accent"), accent);
    QVariantMap customTokens = appSettings().value(QStringLiteral("customTokens")).toMap();
    customTokens.remove(QStringLiteral("accent"));
    customTokens.remove(QStringLiteral("accentText"));
    customTokens.remove(QStringLiteral("onAccent"));
    customTokens.remove(QStringLiteral("accentSoft"));
    customTokens.remove(QStringLiteral("accentRing"));
    if (customTokens.isEmpty()) settings.remove(QStringLiteral("ui/customTokens"));
    else settings.setValue(QStringLiteral("ui/customTokens"),
                           QJsonDocument(QJsonObject::fromVariantMap(customTokens)).toJson(QJsonDocument::Compact));
    QApplication::setPalette(coreDeckPalette(currentTheme()));
    refreshJsonHighlighters(this);
    emit uiDataChanged();
}
void MainWindow::setThemeFromUi(const QString& themeValue) {
    const QString theme = themeValue.trimmed().toLower();
    static const QSet<QString> supported{QStringLiteral("graphite"),QStringLiteral("midnight-navy"),QStringLiteral("oled-black"),QStringLiteral("light"),QStringLiteral("paper-light"),QStringLiteral("sand-light"),QStringLiteral("system")};
    if (!supported.contains(theme)) return;
    QSettings settings;
    settings.setValue(QStringLiteral("ui/theme"), theme);
    settings.remove(QStringLiteral("ui/customTokens"));
    if (theme == QStringLiteral("paper-light") || theme == QStringLiteral("sand-light"))
        settings.setValue(QStringLiteral("ui/lightPreset"), theme);
    else if (theme != QStringLiteral("system"))
        settings.setValue(QStringLiteral("ui/darkPreset"), theme);
    QApplication::setPalette(coreDeckPalette(theme));
    refreshJsonHighlighters(this);
    emit uiDataChanged();
}
bool MainWindow::importThemeFromFile(const QString& path) {
    const QUrl url(path.trimmed());
    const QString localPath = url.isLocalFile() ? url.toLocalFile() : path.trimmed();
    if (localPath.isEmpty()) return false;
    QFile file(localPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text) || file.size() > 64 * 1024) return false;
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) return false;
    const QJsonObject object = document.object();
    const QString theme = object.value(QStringLiteral("theme")).toString().trimmed().toLower();
    const QString accent = object.value(QStringLiteral("accent")).toString().trimmed().toLower();
    static const QSet<QString> supportedThemes{
        QStringLiteral("graphite"), QStringLiteral("midnight-navy"), QStringLiteral("oled-black"),
        QStringLiteral("light"), QStringLiteral("paper-light"), QStringLiteral("sand-light"),
        QStringLiteral("system")
    };
    static const QSet<QString> supportedAccents{
        QStringLiteral("blue"), QStringLiteral("teal"), QStringLiteral("violet"),
        QStringLiteral("amber"), QStringLiteral("rose")
    };
    if (!supportedThemes.contains(theme) || !supportedAccents.contains(accent)) return false;
    QVariantMap customTokens;
    if (object.contains(QStringLiteral("tokens"))) {
        if (!object.value(QStringLiteral("tokens")).isObject()) return false;
        const QJsonObject tokenObject = object.value(QStringLiteral("tokens")).toObject();
        static const QSet<QString> supportedTokenNames{
            QStringLiteral("background"), QStringLiteral("panel"), QStringLiteral("surface"),
            QStringLiteral("secondarySurface"), QStringLiteral("border"), QStringLiteral("borderStrong"),
            QStringLiteral("text"), QStringLiteral("secondaryText"), QStringLiteral("muted"),
            QStringLiteral("accentText"), QStringLiteral("onAccent"),
            QStringLiteral("success"), QStringLiteral("successSoft"), QStringLiteral("warning"),
            QStringLiteral("warningSoft"), QStringLiteral("danger"), QStringLiteral("dangerSoft"),
            QStringLiteral("sunken"), QStringLiteral("amber"), QStringLiteral("accentSoft"),
            QStringLiteral("accentRing")
        };
        for (auto it = tokenObject.constBegin(); it != tokenObject.constEnd(); ++it) {
            if (!supportedTokenNames.contains(it.key()) || !it.value().isString()) return false;
            const QColor tokenColor(it.value().toString());
            if (!tokenColor.isValid()) return false;
            customTokens.insert(it.key(), it.value().toString());
        }
    }
    const QString density = object.value(QStringLiteral("density")).toString(QStringLiteral("comfortable")).toLower();
    const QString uiFont = object.value(QStringLiteral("uiFont")).toString(QStringLiteral("system"));
    const QString codeFont = object.value(QStringLiteral("codeFont")).toString(QStringLiteral("JetBrains Mono"));
    const int cornerRadius = object.value(QStringLiteral("cornerRadius")).toInt(12);
    const int uiScale = object.value(QStringLiteral("uiScale")).toInt(100);
    if ((density != QStringLiteral("compact") && density != QStringLiteral("comfortable") && density != QStringLiteral("spacious")) ||
        (uiFont != QStringLiteral("system") && uiFont != QStringLiteral("Inter") && uiFont != QStringLiteral("Vazirmatn")) ||
        (codeFont != QStringLiteral("JetBrains Mono") && codeFont != QStringLiteral("Monospace")) ||
        cornerRadius < 0 || cornerRadius > 20 || uiScale < 80 || uiScale > 140 || uiScale % 5 != 0)
        return false;
    setThemeFromUi(theme);
    setAccentFromUi(accent);
    setAppearancePreferenceFromUi(QStringLiteral("density"), density);
    setAppearancePreferenceFromUi(QStringLiteral("uiFont"), uiFont);
    setAppearancePreferenceFromUi(QStringLiteral("codeFont"), codeFont);
    setAppearancePreferenceFromUi(QStringLiteral("cornerRadius"), cornerRadius);
    setAppearancePreferenceFromUi(QStringLiteral("uiScale"), uiScale);
    QSettings settings;
    if (customTokens.isEmpty()) {
        settings.remove(QStringLiteral("ui/customTokens"));
    } else {
        settings.setValue(QStringLiteral("ui/customTokens"),
                          QJsonDocument(QJsonObject::fromVariantMap(customTokens)).toJson(QJsonDocument::Compact));
    }
    emit uiDataChanged();
    return true;
}
QVariantList MainWindow::coreExecutables() const {
    QVariantList result;
    const QString appDirectory = QCoreApplication::applicationDirPath();
    const QList<QPair<QString, QString>> detected{
        {QStringLiteral("Xray-core"), XrayAdapter().findExecutable(appDirectory)},
        {QStringLiteral("sing-box"), SingBoxAdapter().findExecutable(appDirectory)}
    };
    for (const auto& core : detected) {
        QVariantMap item;
        item.insert(QStringLiteral("name"), core.first);
        item.insert(QStringLiteral("path"), core.second);
        item.insert(QStringLiteral("installed"), !core.second.isEmpty());
        result.append(item);
    }
    return result;
}
void MainWindow::openCoreManagerDialogFromUi() { emit uiDataChanged(); }
bool MainWindow::saveCorePathsFromUi(const QString& xrayPath, const QString& singBoxPath) {
    const auto validate = [](const QString& path, const QString& label, QString* error) {
        if (path.trimmed().isEmpty()) return true;
        const QFileInfo info(path.trimmed());
        if (!info.exists() || !info.isFile() || !info.isExecutable()) {
            if (error) *error = label + QStringLiteral(" path is not an executable file.");
            return false;
        }
        QProcess process;
        process.start(info.absoluteFilePath(), {QStringLiteral("version")});
        if (!process.waitForStarted(2500)) {
            if (error) *error = label + QStringLiteral(" could not be started: ") + process.errorString();
            return false;
        }
        if (!process.waitForFinished(6000)) {
            process.kill(); process.waitForFinished();
            if (error) *error = label + QStringLiteral(" version check timed out.");
            return false;
        }
        const QString output = QString::fromLocal8Bit(process.readAllStandardOutput() + process.readAllStandardError()).trimmed();
        if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
            if (error) *error = label + QStringLiteral(" version check failed: ") + output;
            return false;
        }
        return true;
    };
    QString error;
    if (!validate(xrayPath, QStringLiteral("Xray"), &error) ||
        !validate(singBoxPath, QStringLiteral("sing-box"), &error)) {
        coreManagerStatus_ = error;
        emit uiDataChanged();
        return false;
    }
    QSettings settings;
    if (xrayPath.trimmed().isEmpty()) settings.remove(QStringLiteral("cores/xrayPath"));
    else settings.setValue(QStringLiteral("cores/xrayPath"), QFileInfo(xrayPath.trimmed()).absoluteFilePath());
    if (singBoxPath.trimmed().isEmpty()) settings.remove(QStringLiteral("cores/singBoxPath"));
    else settings.setValue(QStringLiteral("cores/singBoxPath"), QFileInfo(singBoxPath.trimmed()).absoluteFilePath());
    coreManagerStatus_ = QStringLiteral("Core paths saved and executable checks passed.");
    emit uiDataChanged();
    return true;
}
QVariantMap MainWindow::dashboardTraffic() const {
    quint64 uploadRate = 0, downloadRate = 0, uploadedBytes = 0, downloadedBytes = 0;
    for (auto it = trafficRates_.cbegin(); it != trafficRates_.cend(); ++it) {
        uploadRate += it.value().first;
        downloadRate += it.value().second;
    }
    for (auto it = trafficCounters_.cbegin(); it != trafficCounters_.cend(); ++it) {
        uploadedBytes += it.value().first;
        downloadedBytes += it.value().second;
    }
    QVariantMap result;
    result.insert(QStringLiteral("uploadRate"), QVariant::fromValue(uploadRate));
    result.insert(QStringLiteral("downloadRate"), QVariant::fromValue(downloadRate));
    result.insert(QStringLiteral("uploadedBytes"), QVariant::fromValue(uploadedBytes));
    result.insert(QStringLiteral("downloadedBytes"), QVariant::fromValue(downloadedBytes));
    return result;
}
void MainWindow::resetTrafficCountersFromUi() {
    const QDate today = QDate::currentDate();
    trafficCounters_.clear();
    for (const auto& instance : registry_.all())
        trafficCounters_.insert(instance.id, qMakePair(quint64(0), quint64(0)));
    dailyTrafficTotals_ = qMakePair(quint64(0), quint64(0));
    dailyTrafficDate_ = today;
    QSettings settings;
    settings.setValue(QStringLiteral("traffic/daily/date"), today.toString(Qt::ISODate));
    settings.setValue(QStringLiteral("traffic/daily/upload"), QVariant::fromValue<qulonglong>(0));
    settings.setValue(QStringLiteral("traffic/daily/download"), QVariant::fromValue<qulonglong>(0));
    updateTrafficPresentation();
    emit uiDataChanged();
}
QVariantMap MainWindow::dashboardDailyTraffic() const {
    QVariantMap result;
    result.insert(QStringLiteral("uploadedBytes"), QVariant::fromValue(dailyTrafficTotals_.first));
    result.insert(QStringLiteral("downloadedBytes"), QVariant::fromValue(dailyTrafficTotals_.second));
    result.insert(QStringLiteral("totalBytes"), QVariant::fromValue(dailyTrafficTotals_.first + dailyTrafficTotals_.second));
    return result;
}
bool MainWindow::reorderPinnedServersFromUi(const QVariantList& orderedIds) {
    if (!profileRepository_ || qmlSelectedProfileId_.isNull()) return false;
    QList<QUuid> order;
    QSet<QUuid> unique;
    for (const auto& value : orderedIds) {
        const QUuid id(value.toString());
        if (id.isNull() || unique.contains(id)) return false;
        unique.insert(id);
        order.append(id);
    }
    if (!profileRepository_->reorderPinnedServers(qmlSelectedProfileId_, order)) {
        QMessageBox::warning(this, QStringLiteral("Reorder pinned servers"), profileRepository_->lastError());
        return false;
    }
    refreshProfileServers(qmlSelectedProfileId_);
    emit uiDataChanged();
    return true;
}
QVariantList MainWindow::selectedProfileSubscriptions() const {
    QVariantList result;
    if (!profileRepository_ || qmlSelectedProfileId_.isNull()) return result;
    for (const auto& subscription : profileRepository_->subscriptions(qmlSelectedProfileId_)) {
        QVariantMap item;
        item.insert(QStringLiteral("id"), subscription.id.toString(QUuid::WithoutBraces));
        item.insert(QStringLiteral("name"), subscription.name);
        item.insert(QStringLiteral("url"), subscription.url);
        item.insert(QStringLiteral("enabled"), subscription.enabled);
        item.insert(QStringLiteral("intervalMinutes"), subscription.updateIntervalMinutes);
        item.insert(QStringLiteral("lastUpdatedUtc"), subscription.lastUpdatedUtc);
        result.append(item);
    }
    return result;
}
bool MainWindow::saveSubscriptionFromUi(const QString& subscriptionId, const QString& nameValue, const QString& urlValue, int intervalMinutes, bool enabled) {
    if (!profileRepository_ || qmlSelectedProfileId_.isNull()) return false;
    const QString name = nameValue.trimmed();
    const QUrl url(urlValue.trimmed());
    if (name.isEmpty() || (url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("https")) || url.host().isEmpty()) {
        proxyChainStatus_ = QStringLiteral("Enter a name and a valid HTTP(S) subscription URL.");
        emit uiDataChanged(); return false;
    }
    Subscription subscription;
    const QUuid id(subscriptionId);
    if (!id.isNull()) {
        const auto items = profileRepository_->subscriptions(qmlSelectedProfileId_);
        const auto found = std::find_if(items.cbegin(), items.cend(), [&](const Subscription& item) { return item.id == id; });
        if (found == items.cend()) return false;
        subscription = *found;
    }
    subscription.profileId = qmlSelectedProfileId_;
    subscription.name = name;
    subscription.url = url.toString(QUrl::FullyEncoded);
    subscription.updateIntervalMinutes = qBound(5, intervalMinutes, 10080);
    subscription.enabled = enabled;
    if (!profileRepository_->saveSubscription(subscription)) {
        proxyChainStatus_ = profileRepository_->lastError(); emit uiDataChanged(); return false;
    }
    if (enabled) fetchSubscription(subscription);
    emit uiDataChanged();
    return true;
}
bool MainWindow::removeSubscriptionFromUi(const QString& subscriptionId) {
    if (!profileRepository_ || qmlSelectedProfileId_.isNull()) return false;
    const QUuid id(subscriptionId);
    if (id.isNull() || !profileRepository_->removeSubscription(id)) {
        proxyChainStatus_ = profileRepository_->lastError(); emit uiDataChanged(); return false;
    }
    emit uiDataChanged();
    return true;
}
void MainWindow::refreshProfileSubscriptionsFromUi() {
    if (!qmlSelectedProfileId_.isNull()) refreshProfileSubscriptions(qmlSelectedProfileId_);
    emit uiDataChanged();
}
QVariantList MainWindow::selectedProfileServers() const {
    if(selectedProfileServersCacheValid_&&selectedProfileServersCacheProfileId_==qmlSelectedProfileId_)return selectedProfileServersCache_;
    QVariantList result;
    if (!profileRepository_ || qmlSelectedProfileId_.isNull()) {
        selectedProfileServersCache_.clear();selectedProfileServersCacheProfileId_=qmlSelectedProfileId_;selectedProfileServersCacheValid_=true;return selectedProfileServersCache_;
    }
    const auto profileServers=profileRepository_->servers(qmlSelectedProfileId_);
    QSet<QUuid> chainDependencies,dialerDependencies,assignedServers;
    for(const auto& instance:registry_.all()){
        if(instance.profileId!=qmlSelectedProfileId_)continue;
        if(!instance.serverId.isNull())assignedServers.insert(instance.serverId);
        for(const auto& hopId:instance.chainServerIds)assignedServers.insert(hopId);
    }
    for(const auto& server:profileServers){
        const auto settings=QJsonDocument::fromJson(server.settingsJson.toUtf8()).object();
        if(server.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0){
            for(const auto& value:settings.value(QStringLiteral("serverIds")).toArray())chainDependencies.insert(QUuid(value.toString()));
        }else{
            for(const auto& value:settings.value(QStringLiteral("dialerServerIds")).toArray())dialerDependencies.insert(QUuid(value.toString()));
        }
    }
    QHash<QUuid,QString> serverNames;serverNames.reserve(profileServers.size());for(const auto& candidate:profileServers)serverNames.insert(candidate.id,candidate.name);
    for (const auto& server : profileServers) {
        QVariantMap item;
        item.insert(QStringLiteral("id"), server.id.toString(QUuid::WithoutBraces));
        item.insert(QStringLiteral("name"), server.name);
        item.insert(QStringLiteral("protocol"), server.protocol.toUpper());
        item.insert(QStringLiteral("address"), server.address);
        item.insert(QStringLiteral("port"), server.port);
        item.insert(QStringLiteral("enabled"), server.enabled);
        item.insert(QStringLiteral("pinned"), server.pinned);
        item.insert(QStringLiteral("pinnedOrder"), server.pinnedOrder);
        item.insert(QStringLiteral("sortOrder"), server.sortOrder);
        item.insert(QStringLiteral("chain"), server.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0);
        item.insert(QStringLiteral("isChainDependency"),chainDependencies.contains(server.id));
        item.insert(QStringLiteral("isDialerDependency"),dialerDependencies.contains(server.id));
        item.insert(QStringLiteral("isAssignedToInstance"),assignedServers.contains(server.id));
        item.insert(QStringLiteral("subscription"), !server.subscriptionId.isNull());
        item.insert(QStringLiteral("subscriptionId"), server.subscriptionId.toString(QUuid::WithoutBraces));
        const QJsonObject protocolSettings = QJsonDocument::fromJson(server.settingsJson.toUtf8()).object();
        item.insert(QStringLiteral("chainHopCount"), protocolSettings.value(QStringLiteral("serverIds")).toArray().size());
        const auto dialerValue=protocolSettings.value(QStringLiteral("dialerServerIds"));
        item.insert(QStringLiteral("hasDialerRoute"), !dialerValue.isUndefined()&&(!dialerValue.isArray()||!dialerValue.toArray().isEmpty()));
        QStringList dialerRouteNames;
        for (const auto& hopValue : dialerValue.toArray()) {
            const QString hopName=serverNames.value(QUuid(hopValue.toString()));
            if(!hopName.isEmpty())dialerRouteNames.append(hopName);
        }
        item.insert(QStringLiteral("dialerRoute"), dialerRouteNames.join(QStringLiteral(" → ")));
        const QString transport = protocolSettings.value(QStringLiteral("net")).toString(QStringLiteral("raw"));
        const QString security = protocolSettings.value(QStringLiteral("security")).toString(QStringLiteral("none"));
        item.insert(QStringLiteral("transport"), transport);
        item.insert(QStringLiteral("security"), security);
        item.insert(QStringLiteral("transportSecurity"), server.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0
            ? QStringLiteral("—") : transport + QStringLiteral(" · ") + security.toUpper());
        QStringList transportParts;
        if(server.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0)transportParts.append(QStringLiteral("Proxy Chain"));
        else if(!transport.isEmpty())transportParts.append(transport.toUpper());
        const QString mode=protocolSettings.value(QStringLiteral("mode")).toString();
        if(!mode.isEmpty())transportParts.append(QStringLiteral("mode ")+mode);
        const QString flow=protocolSettings.value(QStringLiteral("flow")).toString();
        if(!flow.isEmpty()&&flow!=QStringLiteral("none"))transportParts.append(flow);
        const QString headerType=protocolSettings.value(QStringLiteral("headerType")).toString();
        if(!headerType.isEmpty()&&headerType!=QStringLiteral("none"))transportParts.append(QStringLiteral("header ")+headerType);
        const QString path=protocolSettings.value(QStringLiteral("path")).toString();
        if(!path.isEmpty()&&path!=QStringLiteral("/"))transportParts.append(QStringLiteral("path ")+path);
        const QString host=protocolSettings.value(QStringLiteral("host")).toString();
        if(!host.isEmpty())transportParts.append(QStringLiteral("host ")+host);
        const QString serviceName=protocolSettings.value(QStringLiteral("serviceName")).toString();
        if(!serviceName.isEmpty())transportParts.append(QStringLiteral("service ")+serviceName);
        if(!security.isEmpty()&&security!=QStringLiteral("none"))transportParts.append(security.toUpper());
        const QString sni=protocolSettings.value(QStringLiteral("sni")).toString();
        if(!sni.isEmpty())transportParts.append(QStringLiteral("SNI ")+sni);
        const QString fingerprint=protocolSettings.value(QStringLiteral("fp")).toString();
        if(!fingerprint.isEmpty())transportParts.append(QStringLiteral("FP ")+fingerprint);
        item.insert(QStringLiteral("transportDetails"),transportParts.join(QStringLiteral(" · ")));
        const qint64 tcpMs=tcpLatencyMs_.value(server.id,server.tcpLatencyMs);
        const qint64 realMs=realLatencyMs_.value(server.id,server.realLatencyMs);
        const double speedMbps=downloadSpeedsMbps_.value(server.id,server.downloadSpeedMbps);
        const QString tcpResult=latencyResults_.value(server.id,server.tcpTestResult);
        item.insert(QStringLiteral("ping"),tcpResult);item.insert(QStringLiteral("pingMs"),tcpMs);item.insert(QStringLiteral("tcpResult"),tcpResult);
        item.insert(QStringLiteral("realResult"),serverCoreTestStatus_.value(server.id).contains(QStringLiteral("real"),Qt::CaseInsensitive)?serverCoreTestStatus_.value(server.id):server.realTestResult);item.insert(QStringLiteral("speedResult"),serverCoreTestStatus_.value(server.id).contains(QStringLiteral("download"),Qt::CaseInsensitive)?serverCoreTestStatus_.value(server.id):server.speedTestResult);
        item.insert(QStringLiteral("realLatencyMs"),realMs);item.insert(QStringLiteral("downloadMbps"),speedMbps);
        const QDateTime storedTestTime=QDateTime::fromString(server.lastTestedAtUtc,Qt::ISODateWithMs);
        const QDateTime lastTestTime=serverLastTestedAt_.value(server.id,storedTestTime);
        item.insert(QStringLiteral("lastTestedAt"),lastTestTime.isValid()?lastTestTime.toMSecsSinceEpoch():0);
        item.insert(QStringLiteral("lastTestedLabel"),lastTestTime.isValid()?lastTestTime.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")):QStringLiteral("Not tested"));
        item.insert(QStringLiteral("selectorLabel"),server.name+QStringLiteral(" · ")+server.address+QStringLiteral(":")+QString::number(server.port)+QStringLiteral(" · ")+server.protocol.toUpper()+QStringLiteral(" · ")+transportParts.join(QStringLiteral(" / "))+QStringLiteral(" · TCP ")+tcpResult+QStringLiteral(" · RTT ")+(realMs>=0?QString::number(realMs)+QStringLiteral(" ms"):server.realTestResult)+QStringLiteral(" · ↓ ")+(speedMbps>=0?QString::number(speedMbps,'f',2)+QStringLiteral(" Mbps"):server.speedTestResult));
        result.append(item);
    }
    selectedProfileServersCache_=result;selectedProfileServersCacheProfileId_=qmlSelectedProfileId_;selectedProfileServersCacheValid_=true;
    return selectedProfileServersCache_;
}
void MainWindow::selectServerForInstanceFromUi(const QString& instanceValue, const QString& serverValue) {
    const QUuid instanceId(instanceValue), serverId(serverValue);
    const Instance* current = registry_.find(instanceId);
    if (!current || serverId.isNull() || !profileRepository_ || !repository_) return;
    if (current->profileId != qmlSelectedProfileId_) return;
    const auto servers = profileRepository_->servers(current->profileId);
    const auto selected = std::find_if(servers.cbegin(), servers.cend(), [&](const Server& server) {
        return server.id == serverId && server.enabled;
    });
    if (selected == servers.cend()) return;
    if (current->serverId == serverId) return;
    const bool wasRunning = current->state == InstanceState::Running;
    Instance updated = *current;
    updated.serverId = serverId;
    updated.chainServerIds.clear();
    QString error;
    const Instance original = *current;
    if (!registry_.update(updated, &error)) {
        appendCoreDeckEvent(QStringLiteral("Could not select server: %1").arg(error));
        return;
    }
    if (!repository_->save(updated)) {
        registry_.update(original, nullptr);
        appendCoreDeckEvent(QStringLiteral("Could not select server: %1").arg(repository_->lastError()));
        return;
    }
    qmlSelectedInstanceId_ = instanceId;
    refreshInstances();
    refreshInstanceDetails();
    appendCoreDeckEvent(QStringLiteral("Selected %1 for Instance %2").arg(selected->name, updated.name));
    invalidateSelectedProfileServersCache();emit uiDataChanged();
    if (wasRunning) restartInstanceFromUi(instanceId.toString(QUuid::WithoutBraces));
}
QString MainWindow::selectedProfileId() const { return qmlSelectedProfileId_.toString(QUuid::WithoutBraces); }
QString MainWindow::selectedInstanceId() const {
    if (registry_.find(qmlSelectedInstanceId_)) return qmlSelectedInstanceId_.toString(QUuid::WithoutBraces);
    const auto all = registry_.all();
    return all.isEmpty() ? QString() : all.first().id.toString(QUuid::WithoutBraces);
}
QVariantMap MainWindow::selectedInstanceData() const {
    const QUuid id(selectedInstanceId());
    const Instance* instance = registry_.find(id);
    if (!instance) return {};
    QVariantMap item;
    item.insert(QStringLiteral("id"), instance->id.toString(QUuid::WithoutBraces));
    item.insert(QStringLiteral("name"), instance->name);
    item.insert(QStringLiteral("core"), coreTypeName(instance->coreType));
    item.insert(QStringLiteral("profileId"), instance->profileId.toString(QUuid::WithoutBraces));
    item.insert(QStringLiteral("serverId"), instance->serverId.toString(QUuid::WithoutBraces));
    item.insert(QStringLiteral("socksPort"), instance->socksPort);
    item.insert(QStringLiteral("httpPort"), instance->httpPort);
    item.insert(QStringLiteral("autoStart"), instance->autoStart);
    item.insert(QStringLiteral("state"), instanceStateName(instance->state));
    item.insert(QStringLiteral("running"), instance->state == InstanceState::Running || instance->state == InstanceState::Starting || instance->state == InstanceState::Stopping);
    item.insert(QStringLiteral("dnsJson"), instance->dnsJson);
    item.insert(QStringLiteral("routingRulesJson"), instance->routingRulesJson);
    for (const auto& row : dashboardInstances()) {
        const QVariantMap summary = row.toMap();
        if (summary.value(QStringLiteral("id")).toString() == item.value(QStringLiteral("id")).toString()) {
            item.insert(QStringLiteral("profile"), summary.value(QStringLiteral("profile")));
            item.insert(QStringLiteral("server"), summary.value(QStringLiteral("server")));
            item.insert(QStringLiteral("chain"), summary.value(QStringLiteral("chain")));
            break;
        }
    }
    return item;
}
int MainWindow::removeDuplicateServersFromUi(const QString& profileValue){
    const QUuid profileId(profileValue);if(profileId.isNull()||!profileRepository_)return 0;
    const auto servers=profileRepository_->servers(profileId);QSet<QUuid> protectedIds;
    for(const auto& instance:registry_.all())if(instance.profileId==profileId){if(!instance.serverId.isNull())protectedIds.insert(instance.serverId);for(const auto& hop:instance.chainServerIds)protectedIds.insert(hop);}
    for(const auto& server:servers){
        const QJsonObject settings=QJsonDocument::fromJson(server.settingsJson.toUtf8()).object();
        const QString dependencyKey=server.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0?QStringLiteral("serverIds"):QStringLiteral("dialerServerIds");
        for(const auto& value:settings.value(dependencyKey).toArray())protectedIds.insert(QUuid(value.toString()));
    }
    QHash<QString,QUuid> fingerprints;QList<QUuid> removals;
    for(const auto& server:servers){
        const auto parsed=QJsonDocument::fromJson(server.settingsJson.toUtf8());
        const QString normalizedSettings=parsed.isObject()?QString::fromUtf8(parsed.toJson(QJsonDocument::Compact)):server.settingsJson.trimmed();
        const QString fingerprint=server.protocol.trimmed().toLower()+QLatin1Char('|')+server.address.trimmed().toLower()+QLatin1Char('|')+QString::number(server.port)+QLatin1Char('|')+normalizedSettings;
        if(!fingerprints.contains(fingerprint)){fingerprints.insert(fingerprint,server.id);continue;}
        if(!protectedIds.contains(server.id))removals.append(server.id);
    }
    if(removals.isEmpty())return 0;
    if(!profileRepository_->removeServers(removals)){appendCoreDeckEvent(QStringLiteral("Duplicate cleanup failed: %1").arg(profileRepository_->lastError()));return 0;}
    invalidateSelectedProfileServersCache();emit uiDataChanged();return removals.size();
}
int MainWindow::removeTestedInvalidServersFromUi(const QString& profileValue){
    const QUuid profileId(profileValue);if(profileId.isNull()||!profileRepository_)return 0;
    const auto servers=profileRepository_->servers(profileId);QList<QUuid> removals;QSet<QUuid> protectedIds;
    for(const auto& instance:registry_.all())if(instance.profileId==profileId){if(!instance.serverId.isNull())protectedIds.insert(instance.serverId);for(const auto& hop:instance.chainServerIds)protectedIds.insert(hop);}
    for(const auto& server:servers){
        const QJsonObject settings=QJsonDocument::fromJson(server.settingsJson.toUtf8()).object();
        const QString dependencyKey=server.protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0?QStringLiteral("serverIds"):QStringLiteral("dialerServerIds");
        for(const auto& value:settings.value(dependencyKey).toArray())protectedIds.insert(QUuid(value.toString()));
    }
    for(const auto& server:servers){
        const QString result=server.realTestResult.trimmed();
        const QString speedResult=server.speedTestResult.trimmed();
        const bool tested=(!result.isEmpty()&&result!=QStringLiteral("—"))||(!speedResult.isEmpty()&&speedResult!=QStringLiteral("—"));
        const bool invalid=tested&&(result.startsWith(QStringLiteral("INVALID:"),Qt::CaseInsensitive)||result.contains(QStringLiteral("REQUEST FAILED"),Qt::CaseInsensitive)||result.contains(QStringLiteral("SOCKS inbound did not become ready"),Qt::CaseInsensitive)||speedResult.startsWith(QStringLiteral("INVALID:"),Qt::CaseInsensitive)||speedResult.contains(QStringLiteral("REQUEST FAILED"),Qt::CaseInsensitive));
        if(invalid&&!protectedIds.contains(server.id))removals.append(server.id);
    }
    if(removals.isEmpty())return 0;
    if(!profileRepository_->removeServers(removals)){appendCoreDeckEvent(QStringLiteral("Invalid-server cleanup failed: %1").arg(profileRepository_->lastError()));return 0;}
    invalidateSelectedProfileServersCache();emit uiDataChanged();return removals.size();
}
void MainWindow::editServerFromUi(const QString& profileValue, const QString& serverValue) {
    const QUuid profileId(profileValue), serverId(serverValue);
    auto* table = profileTables_.value(profileId.toString(QUuid::WithoutBraces), nullptr);
    if (!table || serverId.isNull()) return;
    for (int row = 0; row < table->rowCount(); ++row)
        if (table->item(row, 0) && QUuid(table->item(row, 0)->data(Qt::UserRole).toString()) == serverId) {
            table->setCurrentCell(row, 0); table->selectRow(row); break;
        }
    for (int i = 0; i < workspaceTabs_->count(); ++i)
        if (QUuid(workspaceTabs_->widget(i)->property("profileId").toString()) == profileId) { workspaceTabs_->setCurrentIndex(i); break; }
    editSelectedServer();
    emit uiDataChanged();
}
void MainWindow::removeServerFromUi(const QString& profileValue, const QString& serverValue) {
    const QUuid profileId(profileValue), serverId(serverValue);
    auto* table = profileTables_.value(profileId.toString(QUuid::WithoutBraces), nullptr);
    if (!table || serverId.isNull()) return;
    for (int row = 0; row < table->rowCount(); ++row)
        if (table->item(row, 0) && QUuid(table->item(row, 0)->data(Qt::UserRole).toString()) == serverId) {
            table->setCurrentCell(row, 0); table->selectRow(row); break;
        }
    for (int i = 0; i < workspaceTabs_->count(); ++i)
        if (QUuid(workspaceTabs_->widget(i)->property("profileId").toString()) == profileId) { workspaceTabs_->setCurrentIndex(i); break; }
    QSettings confirmations;
    const QVariant previous = confirmations.value(QStringLiteral("general/confirmDestructive"), true);
    confirmations.setValue(QStringLiteral("general/confirmDestructive"), false);
    removeSelectedServer();
    confirmations.setValue(QStringLiteral("general/confirmDestructive"), previous);
    emit uiDataChanged();
}
void MainWindow::toggleServerPinnedFromUi(const QString& profileValue, const QString& serverValue) {
    const QUuid profileId(profileValue), serverId(serverValue);
    if (!profileRepository_ || profileId.isNull() || serverId.isNull()) return;
    bool pinned = false;
    for (const auto& server : profileRepository_->servers(profileId)) if (server.id == serverId) { pinned = server.pinned; break; }
    if (profileRepository_->setServerPinned(serverId, !pinned)) refreshProfileServers(profileId);
    else QMessageBox::warning(this, QStringLiteral("Pin server"), profileRepository_->lastError());
    emit uiDataChanged();
}
bool MainWindow::duplicateServerFromUi(const QString& profileValue, const QString& serverValue) {
    const QUuid profileId(profileValue), serverId(serverValue);
    if (!profileRepository_ || profileId.isNull() || serverId.isNull()) return false;
    const auto servers = profileRepository_->servers(profileId);
    const auto found = std::find_if(servers.cbegin(), servers.cend(), [&](const Server& item) { return item.id == serverId; });
    if (found == servers.cend()) return false;
    Server copy = *found;
    copy.id = QUuid::createUuid();
    copy.name += QStringLiteral(" Copy");
    copy.subscriptionId = {};
    copy.pinned = false;
    copy.pinnedOrder = 0;
    int nextOrder = 0;
    for (const auto& item : servers) nextOrder = qMax(nextOrder, item.sortOrder + 1);
    copy.sortOrder = nextOrder;
    if (!profileRepository_->saveServer(copy)) {
        QMessageBox::warning(this, QStringLiteral("Duplicate server"), profileRepository_->lastError());
        return false;
    }
    appendCoreDeckEvent(QStringLiteral("Duplicated server '%1'").arg(copy.name));
    refreshProfileServers(profileId);
    emit uiDataChanged();
    return true;
}
bool MainWindow::toggleServerEnabledFromUi(const QString& profileValue, const QString& serverValue) {
    const QUuid profileId(profileValue), serverId(serverValue);
    if (!profileRepository_ || profileId.isNull() || serverId.isNull()) return false;
    auto servers = profileRepository_->servers(profileId);
    auto found = std::find_if(servers.begin(), servers.end(), [&](const Server& item) { return item.id == serverId; });
    if (found == servers.end()) return false;
    const bool enable = !found->enabled;
    if (!enable) {
        for (const auto& instance : registry_.all()) {
            if (instance.profileId == profileId && (instance.serverId == serverId || std::find(instance.chainServerIds.cbegin(), instance.chainServerIds.cend(), serverId) != instance.chainServerIds.cend())) {
                QMessageBox::warning(this, QStringLiteral("Server assigned to an Instance"), QStringLiteral("Change the server assignment for Instance '%1' before disabling this server.").arg(instance.name));
                return false;
            }
        }
        for (const auto& chain : servers) {
            if (chain.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) != 0 || chain.id == serverId) continue;
            const auto definition = QJsonDocument::fromJson(chain.settingsJson.toUtf8()).object();
            for (const auto& hop : definition.value(QStringLiteral("serverIds")).toArray()) {
                if (QUuid(hop.toString()) == serverId) {
                    QMessageBox::warning(this, QStringLiteral("Server is used by a Proxy Chain"), QStringLiteral("Edit Proxy Chain '%1' before disabling this hop.").arg(chain.name));
                    return false;
                }
            }
        }
    }
    found->enabled = enable;
    if (!profileRepository_->saveServer(*found)) {
        QMessageBox::warning(this, QStringLiteral("Update server"), profileRepository_->lastError());
        return false;
    }
    appendCoreDeckEvent(QStringLiteral("Server '%1' %2").arg(found->name, enable ? QStringLiteral("enabled") : QStringLiteral("disabled")));
    refreshProfileServers(profileId);
    emit uiDataChanged();
    return true;
}
bool MainWindow::moveServerFromUi(const QString& profileValue, const QString& serverValue, int direction) {
    const QUuid profileId(profileValue), serverId(serverValue);
    if (!profileRepository_ || profileId.isNull() || serverId.isNull() || (direction != -1 && direction != 1)) return false;
    const auto servers = profileRepository_->servers(profileId);
    const auto selected = std::find_if(servers.cbegin(), servers.cend(), [&](const Server& item) { return item.id == serverId; });
    if (selected == servers.cend()) return false;
    if (selected->pinned) {
        QList<QUuid> pinnedIds;
        for (const auto& item : servers) if (item.pinned) pinnedIds.append(item.id);
        const int index = pinnedIds.indexOf(serverId), target = index + direction;
        if (index < 0 || target < 0 || target >= pinnedIds.size()) return false;
        pinnedIds.swapItemsAt(index, target);
        if (!profileRepository_->reorderPinnedServers(profileId, pinnedIds)) {
            QMessageBox::warning(this, QStringLiteral("Reorder pinned servers"), profileRepository_->lastError());
            return false;
        }
    } else {
        QList<Server> unpinned;
        for (const auto& item : servers) if (!item.pinned) unpinned.append(item);
        auto current = std::find_if(unpinned.begin(), unpinned.end(), [&](const Server& item) { return item.id == serverId; });
        if (current == unpinned.end()) return false;
        const int index = static_cast<int>(std::distance(unpinned.begin(), current)), target = index + direction;
        if (target < 0 || target >= unpinned.size()) return false;
        unpinned.swapItemsAt(index, target);
        for (int i = 0; i < unpinned.size(); ++i) {
            unpinned[i].sortOrder = i;
            if (!profileRepository_->saveServer(unpinned.at(i))) {
                QMessageBox::warning(this, QStringLiteral("Reorder servers"), profileRepository_->lastError());
                return false;
            }
        }
    }
    refreshProfileServers(profileId);
    emit uiDataChanged();
    return true;
}
bool MainWindow::moveServerToProfileFromUi(const QString& profileValue, const QString& serverValue, const QString& targetValue) {
    const QUuid profileId(profileValue), serverId(serverValue), targetId(targetValue);
    if (!profileRepository_ || profileId.isNull() || serverId.isNull() || targetId.isNull() || profileId == targetId) return false;
    const auto profiles = profileRepository_->profiles();
    if (std::none_of(profiles.cbegin(), profiles.cend(), [&](const Profile& item) { return item.id == targetId; })) return false;
    const auto servers = profileRepository_->servers(profileId);
    const auto found = std::find_if(servers.cbegin(), servers.cend(), [&](const Server& item) { return item.id == serverId; });
    if (found == servers.cend()) return false;
    if (!found->subscriptionId.isNull() || found->protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0) {
        QMessageBox::warning(this, QStringLiteral("Move server"), QStringLiteral("Subscription servers and Proxy Chains cannot be moved independently."));
        return false;
    }
    for (const auto& instance : registry_.all()) {
        if (instance.profileId == profileId && (instance.serverId == serverId || std::find(instance.chainServerIds.cbegin(), instance.chainServerIds.cend(), serverId) != instance.chainServerIds.cend())) {
            QMessageBox::warning(this, QStringLiteral("Server in use"), QStringLiteral("Remove this server from its Instance before moving it to another Profile."));
            return false;
        }
    }
    const auto movedSettingsDocument=QJsonDocument::fromJson(found->settingsJson.toUtf8());
    if(!movedSettingsDocument.isObject()){
        QMessageBox::warning(this,QStringLiteral("Move server"),QStringLiteral("This Server has malformed settings and cannot be moved safely."));return false;
    }
    const auto movedDialerIds=movedSettingsDocument.object().value(QStringLiteral("dialerServerIds"));
    if(!movedDialerIds.isUndefined()&&(!movedDialerIds.isArray()||!movedDialerIds.toArray().isEmpty())){
        QMessageBox::warning(this,QStringLiteral("Move server"),QStringLiteral("This Server uses dial-through Hops. Export the entire Profile to preserve its dependencies."));return false;
    }
    for (const auto& chain : servers) {
        if (chain.protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0) {
            QJsonParseError chainError;
            const auto chainDocument=QJsonDocument::fromJson(chain.settingsJson.toUtf8(),&chainError);
            if(chainError.error!=QJsonParseError::NoError||!chainDocument.isObject()||!chainDocument.object().value(QStringLiteral("serverIds")).isArray()){
                QMessageBox::warning(this,QStringLiteral("Move server"),QStringLiteral("Cannot safely move this Server because Proxy Chain '%1' has malformed dependencies.").arg(chain.name));return false;
            }
            for (const auto& hop : chainDocument.object().value(QStringLiteral("serverIds")).toArray()) {
                const QUuid hopId(hop.toString());
                if(!hop.isString()||hopId.isNull()){
                    QMessageBox::warning(this,QStringLiteral("Move server"),QStringLiteral("Cannot safely move this Server because Proxy Chain '%1' contains an invalid Hop ID.").arg(chain.name));return false;
                }
                if (hopId == serverId) {
                    QMessageBox::warning(this, QStringLiteral("Server is a chain dependency"), QStringLiteral("Edit Proxy Chain '%1' before moving this hop.").arg(chain.name));
                    return false;
                }
            }
        } else if(chain.id!=serverId) {
            QJsonParseError parseError;
            const auto document=QJsonDocument::fromJson(chain.settingsJson.toUtf8(),&parseError);
            if(parseError.error!=QJsonParseError::NoError||!document.isObject()){
                QMessageBox::warning(this,QStringLiteral("Move server"),QStringLiteral("Cannot safely move this Server because '%1' has malformed settings.").arg(chain.name));return false;
            }
            const auto dialerIds=document.object().value(QStringLiteral("dialerServerIds"));
            if(!dialerIds.isUndefined()&&!dialerIds.isArray()){
                QMessageBox::warning(this,QStringLiteral("Move server"),QStringLiteral("Cannot safely move this Server because '%1' has malformed dial-through dependencies.").arg(chain.name));return false;
            }
            for(const auto& hop:dialerIds.toArray()){
                const QUuid hopId(hop.toString());
                if(!hop.isString()||hopId.isNull()){
                    QMessageBox::warning(this,QStringLiteral("Move server"),QStringLiteral("Cannot safely move this Server because '%1' contains an invalid dial-through Hop ID.").arg(chain.name));return false;
                }
                if(hopId==serverId){
                    QMessageBox::warning(this,QStringLiteral("Server is a dial-through dependency"),QStringLiteral("Edit or remove the dial-through route on '%1' before moving this Hop.").arg(chain.name));return false;
                }
            }
        }
    }
    Server moved = *found;
    moved.profileId = targetId;
    moved.pinned = false;
    moved.pinnedOrder = 0;
    const auto targetServers = profileRepository_->servers(targetId);
    int nextOrder = 0;
    for (const auto& item : targetServers) nextOrder = qMax(nextOrder, item.sortOrder + 1);
    moved.sortOrder = nextOrder;
    if (!profileRepository_->saveServer(moved)) {
        QMessageBox::warning(this, QStringLiteral("Move server"), profileRepository_->lastError());
        return false;
    }
    refreshProfileServers(profileId);
    refreshProfileServers(targetId);
    emit uiDataChanged();
    return true;
}
bool MainWindow::assignServerToInstanceFromUi(const QString& profileValue, const QString& serverValue, const QString& instanceValue) {
    const QUuid profileId(profileValue), serverId(serverValue), instanceId(instanceValue);
    if (!profileRepository_ || profileId.isNull() || serverId.isNull() || instanceId.isNull() || !repository_) return false;
    const auto servers = profileRepository_->servers(profileId);
    const auto server = std::find_if(servers.cbegin(), servers.cend(), [&](const Server& item) { return item.id == serverId; });
    if (server == servers.cend() || !server->enabled) {
        QMessageBox::warning(this, QStringLiteral("Assign server"), QStringLiteral("The selected server is missing or disabled."));
        return false;
    }
    const Instance* owner = registry_.find(instanceId);
    if (!owner || owner->profileId != profileId) {
        QMessageBox::warning(this, QStringLiteral("Assign server"), QStringLiteral("The selected Instance does not use this Profile."));
        return false;
    }
    if (owner->state != InstanceState::Stopped && owner->state != InstanceState::Failed) {
        QMessageBox::warning(this, QStringLiteral("Instance is running"), QStringLiteral("Stop Instance '%1' before changing its assigned server.").arg(owner->name));
        return false;
    }
    Instance updated = *owner;
    updated.serverId = serverId;
    updated.chainServerIds.clear();
    if (!repository_->save(updated)) {
        QMessageBox::warning(this, QStringLiteral("Assign server"), repository_->lastError());
        return false;
    }
    registry_.update(updated);
    qmlSelectedInstanceId_ = instanceId;
    refreshInstances();
    refreshInstanceDetails();
    emit uiDataChanged();
    return true;
}

void MainWindow::copyServerToClipboardFromUi(const QString& profileValue, const QString& serverValue) {
    const QUuid profileId(profileValue), serverId(serverValue);
    if (!profileRepository_ || profileId.isNull() || serverId.isNull()) return;
    const auto servers = profileRepository_->servers(profileId);
    const auto found = std::find_if(servers.cbegin(), servers.cend(), [&](const Server& item) { return item.id == serverId; });
    if (found == servers.cend()) return;
    if (found->protocol.compare(QStringLiteral("chain"),Qt::CaseInsensitive)==0) {
        QMessageBox::information(this,QStringLiteral("Copy Proxy Chain"),QStringLiteral("Use Export Proxy Chain to copy a Chain together with all of its Hop dependencies."));
        return;
    }
    QJsonParseError settingsError;
    const auto settingsDocument=QJsonDocument::fromJson(found->settingsJson.toUtf8(),&settingsError);
    if(settingsError.error!=QJsonParseError::NoError||!settingsDocument.isObject()){
        QMessageBox::warning(this,QStringLiteral("Copy server JSON"),QStringLiteral("This Server has malformed settings JSON and cannot be copied."));return;
    }
    const QJsonObject settings=settingsDocument.object();
    const auto dialerValue=settings.value(QStringLiteral("dialerServerIds"));
    if(!dialerValue.isUndefined()&&(!dialerValue.isArray()||!dialerValue.toArray().isEmpty())){
        QMessageBox::information(this,QStringLiteral("Copy routed Server"),QStringLiteral("This Server uses a dial-through route. Export its Profile to preserve all required dependencies."));
        return;
    }
    QJsonObject object{{QStringLiteral("name"), found->name}, {QStringLiteral("protocol"), found->protocol},
        {QStringLiteral("sourceProfileId"), profileId.toString(QUuid::WithoutBraces)}, {QStringLiteral("address"), found->address},
        {QStringLiteral("port"), static_cast<int>(found->port)}, {QStringLiteral("settings"), settings}};
    QJsonArray array; array.append(object);
    QApplication::clipboard()->setText(QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact)));
    statusBar()->showMessage(QStringLiteral("Copied '%1'. Paste it into another Profile to duplicate this direct Server.").arg(found->name), 5000);
}
void MainWindow::testServerFromUi(const QString& profileValue,const QString& serverValue,const QString& mode) {
    const QUuid profileId(profileValue),serverId(serverValue);
    if(mode.compare(QStringLiteral("tcp"),Qt::CaseInsensitive)==0)testServerLatency(profileId,serverId);
    else if(mode.compare(QStringLiteral("real"),Qt::CaseInsensitive)==0||mode.compare(QStringLiteral("speed"),Qt::CaseInsensitive)==0)
        testAllServerTunnels(profileId,serverId,mode);
}
void MainWindow::testInstanceFromUi(const QString& value) {
    runInstanceHttpTest(QUuid(value), false);
}
void MainWindow::speedTestFromUi(const QString& value) {
    runInstanceHttpTest(QUuid(value), true);
}
void MainWindow::runInstanceHttpTest(const QUuid& instanceId, bool measureSpeed) {
    const Instance* instance = registry_.find(instanceId);
    if (!instance) return;
    if (instance->state != InstanceState::Running) {
        instanceTestResults_.insert(instanceId, QVariantMap{
            {QStringLiteral("status"), QStringLiteral("Failed")},
            {QStringLiteral("message"), QStringLiteral("Start this Instance before testing its SOCKS5 tunnel.")}});
        emit uiDataChanged();
        return;
    }
    const int socksPort = instance->socksPort;
    const QString instanceName = instance->name;
    QSettings settings;
    const QUrl downloadUrl(settings.value(QStringLiteral("tests/downloadUrl"),
        QStringLiteral("https://speed.cloudflare.com/__down?bytes=10000000")).toString().trimmed());
    const QUrl uploadUrl(settings.value(QStringLiteral("tests/uploadUrl"),
        QStringLiteral("https://speed.cloudflare.com/__up")).toString().trimmed());
    const int uploadMiB = qBound(1, settings.value(QStringLiteral("tests/uploadMiB"), 2).toInt(), 20);
    const auto validHttpUrl = [](const QUrl& url) {
        return url.isValid() && (url.scheme() == QStringLiteral("http") || url.scheme() == QStringLiteral("https"));
    };
    if (measureSpeed && (!validHttpUrl(downloadUrl) || !validHttpUrl(uploadUrl))) {
        instanceTestResults_.insert(instanceId, QVariantMap{
            {QStringLiteral("status"), QStringLiteral("Failed")},
            {QStringLiteral("message"), QStringLiteral("Speed test URLs must use HTTP or HTTPS.")}});
        emit uiDataChanged();
        return;
    }
    const QUrl tunnelCheckUrl(QStringLiteral("https://www.cloudflare.com/cdn-cgi/trace"));
    auto* manager = new QNetworkAccessManager(this);
    manager->setProxy(QNetworkProxy(QNetworkProxy::Socks5Proxy, QStringLiteral("127.0.0.1"), socksPort));
    instanceTestResults_.insert(instanceId, QVariantMap{
        {QStringLiteral("status"), measureSpeed ? QStringLiteral("Downloading") : QStringLiteral("Testing")},
        {QStringLiteral("message"), QStringLiteral("Checking %1 through SOCKS5 port %2…").arg(instanceName).arg(socksPort)}});
    emit uiDataChanged();
    const QUrl requestUrl = measureSpeed ? downloadUrl : tunnelCheckUrl;
    auto* timer = new QElapsedTimer;
    timer->start();
    QNetworkRequest request(requestUrl);
    request.setRawHeader("User-Agent", "CoreDeck-Network-Test/1.0");
    QNetworkReply* reply = manager->get(request);
    auto receivedBytes = QSharedPointer<qint64>::create(0);
    connect(reply, &QIODevice::readyRead, this, [reply, receivedBytes] {
        *receivedBytes += reply->readAll().size();
    });
    QTimer::singleShot(60000, reply, [reply] { reply->abort(); });
    connect(reply, &QNetworkReply::finished, this,
        [this, manager, reply, timer, instanceId, measureSpeed, uploadUrl, uploadMiB, receivedBytes] {
            *receivedBytes += reply->readAll().size();
            const qint64 elapsed = qMax<qint64>(1, timer->elapsed());
            const auto error = reply->error();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QString errorText = reply->errorString();
            reply->deleteLater();
            delete timer;
            if (error != QNetworkReply::NoError || (measureSpeed && (httpStatus < 200 || httpStatus >= 300))) {
                const QString detail = error != QNetworkReply::NoError ? errorText : QStringLiteral("HTTP %1").arg(httpStatus);
                instanceTestResults_.insert(instanceId, QVariantMap{
                    {QStringLiteral("status"), QStringLiteral("Failed")},
                    {QStringLiteral("message"), QStringLiteral("SOCKS5 request failed: %1").arg(detail)}});
                emit uiDataChanged();
                manager->deleteLater();
                return;
            }
            if (!measureSpeed) {
                instanceTestResults_.insert(instanceId, QVariantMap{
                    {QStringLiteral("status"), QStringLiteral("Passed")},
                    {QStringLiteral("message"), QStringLiteral("SOCKS5 tunnel is reachable; HTTP response received.")}});
                emit uiDataChanged();
                manager->deleteLater();
                return;
            }
            const double downloadMbps = (*receivedBytes * 8.0) / (elapsed * 1000.0);
            instanceTestResults_.insert(instanceId, QVariantMap{
                {QStringLiteral("status"), QStringLiteral("Uploading")},
                {QStringLiteral("message"), QStringLiteral("Download complete. Measuring upload through SOCKS5…")},
                {QStringLiteral("downloadMbps"), downloadMbps}});
            emit uiDataChanged();
            const QByteArray payload(uploadMiB * 1024 * 1024, 'C');
            QNetworkRequest uploadRequest(uploadUrl);
            uploadRequest.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
            uploadRequest.setRawHeader("User-Agent", "CoreDeck-Network-Test/1.0");
            auto* uploadTimer = new QElapsedTimer;
            uploadTimer->start();
            QNetworkReply* uploadReply = manager->post(uploadRequest, payload);
            QTimer::singleShot(60000, uploadReply, [uploadReply] { uploadReply->abort(); });
            connect(uploadReply, &QNetworkReply::finished, this,
                [this, manager, uploadReply, uploadTimer, instanceId, downloadMbps, payloadSize = payload.size()] {
                    const qint64 uploadElapsed = qMax<qint64>(1, uploadTimer->elapsed());
                    const auto uploadError = uploadReply->error();
                    const int uploadHttpStatus = uploadReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                    const bool uploadSucceeded = uploadError == QNetworkReply::NoError && uploadHttpStatus >= 200 && uploadHttpStatus < 300;
                    const QString uploadErrorText = uploadError != QNetworkReply::NoError
                        ? uploadReply->errorString() : QStringLiteral("HTTP %1").arg(uploadHttpStatus);
                    uploadReply->readAll();
                    uploadReply->deleteLater();
                    delete uploadTimer;
                    QVariantMap result{{QStringLiteral("downloadMbps"), downloadMbps}};
                    if (uploadSucceeded) {
                        result.insert(QStringLiteral("uploadMbps"), (payloadSize * 8.0) / (uploadElapsed * 1000.0));
                        result.insert(QStringLiteral("status"), QStringLiteral("Passed"));
                        result.insert(QStringLiteral("message"), QStringLiteral("Download and upload tests completed through SOCKS5."));
                    } else {
                        result.insert(QStringLiteral("status"), QStringLiteral("Partial"));
                        result.insert(QStringLiteral("message"), QStringLiteral("Download succeeded; upload failed: %1").arg(uploadErrorText));
                    }
                    instanceTestResults_.insert(instanceId, result);
                    emit uiDataChanged();
                    manager->deleteLater();
                });
        });
}

bool MainWindow::saveChainFromUi(const QString& name, const QVariantList& orderedHopIds, const QString& chainValue) {
    const QUuid profileId = qmlSelectedProfileId_;
    const QString chainName = name.trimmed();
    if (!profileRepository_ || profileId.isNull()) {
        QMessageBox::information(this, QStringLiteral("Select Profile"), QStringLiteral("Open a Profile before creating a Proxy Chain."));
        return false;
    }
    if (chainName.isEmpty() || orderedHopIds.size() < 2) {
        QMessageBox::warning(this, QStringLiteral("Proxy Chain"), QStringLiteral("Enter a name and select at least two enabled servers."));
        return false;
    }
    const auto available = profileRepository_->servers(profileId);
    QSet<QUuid> unique;
    QJsonArray serverIds;
    for (const auto& value : orderedHopIds) {
        const QUuid id(value.toString());
        const auto found = std::find_if(available.cbegin(), available.cend(), [&](const Server& server) { return server.id == id; });
        if (id.isNull() || unique.contains(id) || found == available.cend() || !found->enabled ||
            found->protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0) {
            QMessageBox::warning(this, QStringLiteral("Proxy Chain"), QStringLiteral("A selected Hop is duplicated, missing, disabled or is itself a Chain."));
            return false;
        }
        unique.insert(id);
        serverIds.append(id.toString(QUuid::WithoutBraces));
    }
    Server chain;
    const QUuid editingId(chainValue);
    if (!editingId.isNull()) {
        const auto existing = std::find_if(available.cbegin(), available.cend(), [&](const Server& server) { return server.id == editingId; });
        if (existing == available.cend() || existing->protocol.compare(QStringLiteral("chain"), Qt::CaseInsensitive) != 0) {
            QMessageBox::warning(this, QStringLiteral("Proxy Chain"), QStringLiteral("The Proxy Chain being edited no longer exists in this Profile."));
            return false;
        }
        chain = *existing;
    }
    chain.profileId = profileId;
    chain.name = chainName;
    chain.protocol = QStringLiteral("chain");
    chain.address = QStringLiteral("chain");
    chain.port = 1;
    if (editingId.isNull()) {
        int nextOrder = 0;
        for (const auto& server : available) nextOrder = qMax(nextOrder, server.sortOrder + 1);
        chain.sortOrder = nextOrder;
    }
    QJsonObject chainSettings;
    if (!chain.settingsJson.trimmed().isEmpty()) {
        QJsonParseError settingsError;
        const QJsonDocument existingSettings = QJsonDocument::fromJson(chain.settingsJson.toUtf8(), &settingsError);
        if (settingsError.error != QJsonParseError::NoError || !existingSettings.isObject()) {
            QMessageBox::warning(this, QStringLiteral("Proxy Chain"), QStringLiteral("Existing Chain metadata is malformed; refusing to overwrite it."));
            return false;
        }
        chainSettings = existingSettings.object();
    }
    // Update only the ordered Hop IDs. Preserve all other Chain metadata so
    // editing the route cannot silently discard profile/archive associations.
    chainSettings.insert(QStringLiteral("serverIds"), serverIds);
    chain.settingsJson = QString::fromUtf8(QJsonDocument(chainSettings).toJson(QJsonDocument::Compact));
    QList<Server> candidates = available;
    if (!editingId.isNull()) {
        candidates.erase(std::remove_if(candidates.begin(), candidates.end(),
            [&](const Server& candidate) { return candidate.id == editingId; }), candidates.end());
    }
    candidates.append(chain);
    const auto resolvedChain = resolveChainServers(candidates, chain);
    if (!resolvedChain.ok()) {
        QMessageBox::warning(this, QStringLiteral("Invalid Proxy Chain"), resolvedChain.error);
        return false;
    }
    if (!profileRepository_->saveServer(chain)) {
        QMessageBox::warning(this, QStringLiteral("Cannot save Proxy Chain"), profileRepository_->lastError());
        return false;
    }
    appendCoreDeckEvent(QStringLiteral("Proxy Chain '%1' %2 with %3 ordered Hops").arg(chainName, editingId.isNull() ? QStringLiteral("added") : QStringLiteral("updated")).arg(serverIds.size()));
    refreshProfileServers(profileId);
    refreshInstances();
    emit uiDataChanged();
    return true;
}
QString MainWindow::selectedProfileName() const {
    if (!profileRepository_ || qmlSelectedProfileId_.isNull()) return {};
    for (const auto& profile : profileRepository_->profiles())
        if (profile.id == qmlSelectedProfileId_) return profile.name;
    return {};
}
QVariantList MainWindow::dashboardProfiles() const {
    QVariantList result;
    if (!profileRepository_) return result;
    for (const auto& profile : profileRepository_->profiles()) {
        QVariantMap item;
        item.insert(QStringLiteral("id"), profile.id.toString(QUuid::WithoutBraces));
        item.insert(QStringLiteral("name"), profile.name);
        const auto servers = profileRepository_->servers(profile.id);
        int manualCount = 0;
        int subscriptionCount = 0;
        for (const auto& server : servers) {
            if (server.subscriptionId.isNull()) ++manualCount;
            else ++subscriptionCount;
        }
        item.insert(QStringLiteral("serverCount"), servers.size());
        item.insert(QStringLiteral("manualCount"), manualCount);
        item.insert(QStringLiteral("subscriptionCount"), subscriptionCount);
        for (const auto& instance : registry_.all()) {
            if (instance.profileId == profile.id) {
                item.insert(QStringLiteral("instanceName"), instance.name);
                item.insert(QStringLiteral("instanceId"), instance.id.toString(QUuid::WithoutBraces));
                item.insert(QStringLiteral("instanceRunning"), instance.state == InstanceState::Running);
                item.insert(QStringLiteral("instanceState"), instanceStateName(instance.state));
                item.insert(QStringLiteral("instanceCore"), coreTypeName(instance.coreType));
                item.insert(QStringLiteral("instanceSocksPort"), instance.socksPort);
                item.insert(QStringLiteral("instanceHttpPort"), instance.httpPort);
                item.insert(QStringLiteral("instanceServerId"), instance.serverId.toString(QUuid::WithoutBraces));
                const auto rates = trafficRates_.value(instance.id);
                const auto totals = trafficCounters_.value(instance.id);
                item.insert(QStringLiteral("instanceUploadRate"), QVariant::fromValue(rates.first));
                item.insert(QStringLiteral("instanceDownloadRate"), QVariant::fromValue(rates.second));
                item.insert(QStringLiteral("instanceUploadedBytes"), QVariant::fromValue(totals.first));
                item.insert(QStringLiteral("instanceDownloadedBytes"), QVariant::fromValue(totals.second));
                break;
            }
        }
        result.append(item);
    }
    return result;
}
void MainWindow::refreshUiData() { if (currentTheme() == QStringLiteral("system")) QApplication::setPalette(coreDeckPalette(QStringLiteral("system"))); emit uiDataChanged(); }
void MainWindow::startInstanceFromUi(const QString& value) {
    const QUuid id(value);
    if (!id.isNull()) startInstance(id, false);
    emit uiDataChanged();
}
void MainWindow::stopInstanceFromUi(const QString& value) {
    const QUuid id(value);
    if (!id.isNull()) processManager_.stop(id);
    emit uiDataChanged();
}
void MainWindow::restartInstanceFromUi(const QString& value) {
    const QUuid id(value);
    if (id.isNull()) return;
    processManager_.stop(id);
    QTimer::singleShot(350, this, [this, id] { startInstance(id, false); emit uiDataChanged(); });
}
void MainWindow::startAllFromUi() { startAllInstances(); emit uiDataChanged(); }
void MainWindow::stopAllFromUi() { stopAllInstances(); emit uiDataChanged(); }
void MainWindow::addInstanceFromUi() {
    if (!repository_ || !repository_->isOpen()) return;
    PortAllocator allocator;
    const auto ports = allocator.findAvailable(registry_.all());
    if (!ports) { QMessageBox::warning(this, QStringLiteral("No free ports"), QStringLiteral("No available adjacent port pair found.")); return; }
    Instance instance;
    instance.name = QStringLiteral("Instance %1").arg(registry_.all().size() + 1);
    instance.socksPort = ports->socks;
    instance.httpPort = ports->http;
    QSettings preferences;
    if (preferences.value(QStringLiteral("cores/defaultType"), static_cast<int>(CoreType::Xray)).toInt() == static_cast<int>(CoreType::SingBox)) instance.coreType = CoreType::SingBox;
    instance.profileId = qmlSelectedProfileId_;
    if (instance.profileId.isNull() && profileRepository_) {
        const auto profiles = profileRepository_->profiles();
        if (!profiles.isEmpty()) instance.profileId = profiles.first().id;
    }
    QString error;
    if (!registry_.add(instance, &error) || !repository_->save(instance)) {
        registry_.remove(instance.id);
        QMessageBox::warning(this, QStringLiteral("Create Instance"), error.isEmpty() ? repository_->lastError() : error);
        return;
    }
    qmlSelectedInstanceId_ = instance.id;
    if (repository_) repository_->setSetting(QStringLiteral("last_active_instance"), instance.id.toString(QUuid::WithoutBraces));
    refreshInstances();
    emit uiDataChanged();
}
void MainWindow::addProfileFromUi() { emit uiDataChanged(); }
bool MainWindow::saveProfileFromUi(const QString& nameValue, const QString& profileIdValue) {
    if (!profileRepository_) return false;
    const QString name = nameValue.trimmed();
    if (name.isEmpty()) return false;
    Profile profile;
    const QUuid id(profileIdValue);
    if (!id.isNull()) {
        const auto profiles = profileRepository_->profiles();
        const auto found = std::find_if(profiles.cbegin(), profiles.cend(), [&](const Profile& item) { return item.id == id; });
        if (found == profiles.cend()) return false;
        profile = *found;
    }
    profile.name = name;
    if (!profileRepository_->saveProfile(profile)) {
        QMessageBox::warning(this, QStringLiteral("Profile"), profileRepository_->lastError());
        return false;
    }
    qmlSelectedProfileId_ = profile.id;
    refreshInstances();
    emit uiDataChanged();
    return true;
}
void MainWindow::backupDataFromUi() { emit uiDataChanged(); }
void MainWindow::backupDataToFile(const QString& path) { backupData(path); }
void MainWindow::restoreDataFromUi() { emit uiDataChanged(); }
void MainWindow::restoreDataFromFile(const QString& path) { restoreData(path); emit uiDataChanged(); }
void MainWindow::selectInstanceFromUi(const QString& value) {
    const QUuid id(value);
    if (id.isNull() || !registry_.find(id)) return;
    qmlSelectedInstanceId_ = id;
    if (!instanceTable_) { emit uiDataChanged(); return; }
    for (int row = 0; row < instanceTable_->rowCount(); ++row)
        if (instanceTable_->item(row, 0) && QUuid(instanceTable_->item(row, 0)->data(Qt::UserRole).toString()) == id) {
            instanceTable_->setCurrentCell(row, 0); instanceTable_->selectRow(row); break;
        }
    emit uiDataChanged();
}
bool MainWindow::saveInstanceSettingsFromUi(const QString& value, const QString& nameValue, const QString& profileValue, const QString& serverValue, const QString& coreValue, int socksPort, int httpPort, bool autoStart, bool restartAfterSave) {
    const QUuid id(value);
    const Instance* current = registry_.find(id);
    if (!current || !repository_) return false;
    const bool wasRunning = current->state == InstanceState::Running;
    if (current->state == InstanceState::Starting || current->state == InstanceState::Stopping) {
        QMessageBox::information(this, QStringLiteral("Instance is changing state"),
            QStringLiteral("Wait for the Instance to finish starting or stopping before saving settings."));
        return false;
    }
    const QString name = nameValue.trimmed();
    const QUuid profileId(profileValue);
    const QString core = coreValue.trimmed().toLower();
    if (name.isEmpty() || socksPort < 1 || socksPort > 65535 || httpPort < 1 || httpPort > 65535 || socksPort == httpPort ||
        (core != QStringLiteral("xray") && core != QStringLiteral("sing-box"))) {
        QMessageBox::warning(this, QStringLiteral("Invalid Instance settings"), QStringLiteral("Enter a name, select a supported Core, and choose two different valid inbound ports."));
        return false;
    }
    if (!profileId.isNull()) {
        const auto profiles = profileRepository_ ? profileRepository_->profiles() : QList<Profile>{};
        if (std::none_of(profiles.cbegin(), profiles.cend(), [&](const Profile& profile) { return profile.id == profileId; })) {
            QMessageBox::warning(this, QStringLiteral("Invalid Profile"), QStringLiteral("The selected Profile no longer exists."));
            return false;
        }
    }
    const QUuid serverId(serverValue);
    if (!serverId.isNull()) {
        if (profileId.isNull() || !profileRepository_) {
            QMessageBox::warning(this, QStringLiteral("Invalid outbound"), QStringLiteral("Select a Profile before assigning an outbound server."));
            return false;
        }
        const auto servers = profileRepository_->servers(profileId);
        const auto selected = std::find_if(servers.cbegin(), servers.cend(), [&](const Server& server) { return server.id == serverId; });
        if (selected == servers.cend() || !selected->enabled) {
            QMessageBox::warning(this, QStringLiteral("Invalid outbound"), QStringLiteral("The selected outbound is missing, disabled or belongs to another Profile."));
            return false;
        }
    }
    for (const auto& other : registry_.all()) {
        if (other.id == id) continue;
        if (other.socksPort == socksPort || other.socksPort == httpPort || other.httpPort == socksPort || other.httpPort == httpPort) {
            QMessageBox::warning(this, QStringLiteral("Port conflict"), QStringLiteral("One of these inbound ports is already assigned to Instance '%1'.").arg(other.name));
            return false;
        }
    }
    const Instance original = *current;
    Instance updated = original;
    updated.name = name;
    updated.profileId = profileId;
    updated.coreType = core == QStringLiteral("sing-box") ? CoreType::SingBox : CoreType::Xray;
    updated.socksPort = static_cast<quint16>(socksPort);
    updated.httpPort = static_cast<quint16>(httpPort);
    updated.autoStart = autoStart;
    updated.serverId = serverId;
    if (updated.serverId != original.serverId || updated.profileId != original.profileId) updated.chainServerIds.clear();
    QString error;
    if (!registry_.update(updated, &error) || !repository_->save(updated)) {
        registry_.update(original, nullptr);
        QMessageBox::warning(this, QStringLiteral("Cannot save Instance"), error.isEmpty() ? repository_->lastError() : error);
        return false;
    }
    qmlSelectedInstanceId_ = id;
    refreshInstances();
    refreshInstanceDetails();
    emit uiDataChanged();
    if (wasRunning && restartAfterSave) restartInstanceFromUi(id.toString(QUuid::WithoutBraces));
    return true;
}

void MainWindow::selectProfileForInstanceFromUi(const QString& profileValue) {
    const QUuid profileId(profileValue);
    if (!profileId.isNull() && profileRepository_) {
        qmlSelectedProfileId_ = profileId;
        refreshProfileServers(profileId);
        emit uiDataChanged();
    }
}
void MainWindow::editInstanceFromUi(const QString& value) { selectInstanceFromUi(value); }
void MainWindow::duplicateInstanceFromUi(const QString& value) { selectInstanceFromUi(value); duplicateSelectedInstance(); emit uiDataChanged(); }
void MainWindow::removeInstanceFromUi(const QString& value) {
    selectInstanceFromUi(value);
    QSettings settings;
    const QVariant previous = settings.value(QStringLiteral("general/confirmDestructive"), true);
    settings.setValue(QStringLiteral("general/confirmDestructive"), false);
    removeSelectedInstance();
    settings.setValue(QStringLiteral("general/confirmDestructive"), previous);
    emit uiDataChanged();
}
void MainWindow::toggleInstanceAutoStartFromUi(const QString& value) { selectInstanceFromUi(value); toggleAutoStart(); emit uiDataChanged(); }
void MainWindow::viewInstanceLogsFromUi(const QString& value) { selectInstanceFromUi(value); }
QString MainWindow::applicationLogsFromUi() const {
    const QString path = StoragePaths::dataDirectory() + QStringLiteral("/coredeck.log");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QStringLiteral("No CoreDeck events have been recorded yet.");
    constexpr qint64 maxBytes = 1024 * 1024;
    if (file.size() > maxBytes) file.seek(file.size() - maxBytes);
    return QString::fromUtf8(file.readAll());
}
QString MainWindow::instanceAccessLogsFromUi(const QString& value) const {
    const QUuid id(value);
    if (id.isNull() || !registry_.find(id))
        return QStringLiteral("Select an Instance to view its access log.");
    const QString path = StoragePaths::instanceDirectory(id) + QStringLiteral("/access.log");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QStringLiteral("No access log file exists for this Instance. Enable access logging in its core configuration to populate this view.");
    constexpr qint64 maxBytes = 1024 * 1024;
    if (file.size() > maxBytes) file.seek(file.size() - maxBytes);
    return QString::fromUtf8(file.readAll());
}
bool MainWindow::saveTextFileFromUi(const QString& text, const QString& path) const {
    const QString requestedPath = path.trimmed();
    if (requestedPath.isEmpty()) return false;
    const QUrl url(requestedPath);
    const QString localPath = url.isLocalFile() ? url.toLocalFile() : requestedPath;
    if (localPath.isEmpty()) return false;
    QSaveFile file(localPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    const QByteArray bytes = text.toUtf8();
    if (file.write(bytes) != bytes.size()) return false;
    return file.commit();
}
QString MainWindow::instanceLogsFromUi(const QString& value) const {
    const QUuid id(value);
    if (id.isNull() || !registry_.find(id)) return {};
    const QString path = StoragePaths::instanceDirectory(id) + QStringLiteral("/core.log");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return QStringLiteral("No core log is available for this Instance yet.");
    constexpr qint64 maxBytes = 1024 * 1024;
    if (file.size() > maxBytes) file.seek(file.size() - maxBytes);
    return QString::fromUtf8(file.readAll());
}
void MainWindow::editInstanceDnsFromUi(const QString& value) { selectInstanceFromUi(value); }
void MainWindow::renameProfileFromUi(const QString& value) { openProfileFromUi(value); editSelectedProfile(); emit uiDataChanged(); }
void MainWindow::duplicateProfileFromUi(const QString& value) {
    const QUuid sourceId(value);
    if (sourceId.isNull() || !profileRepository_) return;
    const auto profiles = profileRepository_->profiles();
    const auto source = std::find_if(profiles.cbegin(), profiles.cend(), [&](const Profile& item) { return item.id == sourceId; });
    if (source == profiles.cend()) return;
    Profile copy;
    if (!profileRepository_->duplicateProfile(sourceId, source->name + QStringLiteral(" Copy"), &copy)) {
        QMessageBox::warning(this, QStringLiteral("Duplicate Profile"), profileRepository_->lastError());
        return;
    }
    qmlSelectedProfileId_ = copy.id;
    refreshInstances();
    emit uiDataChanged();
}
bool MainWindow::deleteProfileFromUi(const QString& value) {
    const QUuid id(value);
    if (id.isNull() || !profileRepository_) return false;
    const auto profiles = profileRepository_->profiles();
    if (profiles.size() <= 1) {
        QMessageBox::warning(this, QStringLiteral("Delete Profile"), QStringLiteral("CoreDeck must retain at least one Profile."));
        return false;
    }
    for (const auto& instance : registry_.all()) {
        if (instance.profileId == id) {
            QMessageBox::warning(this, QStringLiteral("Profile in use"), instance.name + QStringLiteral(" still uses this Profile. Assign another Profile before deleting it."));
            return false;
        }
    }
    if (!profileRepository_->removeProfile(id)) {
        QMessageBox::warning(this, QStringLiteral("Delete Profile"), profileRepository_->lastError());
        return false;
    }
    if (qmlSelectedProfileId_ == id) {
        const auto remaining = profileRepository_->profiles();
        qmlSelectedProfileId_ = remaining.isEmpty() ? QUuid{} : remaining.first().id;
    }
    refreshInstances();
    emit uiDataChanged();
    return true;
}
void MainWindow::testProfileFromUi(const QString& value,const QString& mode) {
    const QUuid profileId(value);
    if(mode.compare(QStringLiteral("tcp"),Qt::CaseInsensitive)==0)testAllServerLatencies(profileId);
    else if(mode.compare(QStringLiteral("real"),Qt::CaseInsensitive)==0||mode.compare(QStringLiteral("speed"),Qt::CaseInsensitive)==0)testAllServerTunnels(profileId,{},mode);
}
void MainWindow::setQmlWindow(QWindow* window) { qmlWindow_ = window; }
void MainWindow::startWindowDrag() { if (qmlWindow_) qmlWindow_->startSystemMove(); }
void MainWindow::startWindowResize(int edge) {
    if (!qmlWindow_) return;
    Qt::Edges edges;
    switch (edge) {
    case 0: edges = Qt::LeftEdge; break;
    case 1: edges = Qt::RightEdge; break;
    case 2: edges = Qt::TopEdge; break;
    case 3: edges = Qt::BottomEdge; break;
    case 4: edges = Qt::TopEdge | Qt::LeftEdge; break;
    case 5: edges = Qt::TopEdge | Qt::RightEdge; break;
    case 6: edges = Qt::BottomEdge | Qt::LeftEdge; break;
    case 7: edges = Qt::BottomEdge | Qt::RightEdge; break;
    default: return;
    }
    qmlWindow_->startSystemResize(edges);
}
void MainWindow::minimizeWindow() { if (qmlWindow_) qmlWindow_->showMinimized(); }
void MainWindow::toggleMaximizeWindow() { if (qmlWindow_) qmlWindow_->visibility() == QWindow::Maximized ? qmlWindow_->showNormal() : qmlWindow_->showMaximized(); }
void MainWindow::closeWindow() { if (qmlWindow_) qmlWindow_->close(); QCoreApplication::quit(); }
void MainWindow::openPageFromUi(int index) { if (workspaceTabs_ && index >= 0 && index < workspaceTabs_->count()) workspaceTabs_->setCurrentIndex(index); }
void MainWindow::copySelectedServerFromUi() { copySelectedServer(); }
void MainWindow::pasteServersFromUi() { pasteServers(); }
void MainWindow::showAboutFromUi() { emit uiDataChanged(); }
void MainWindow::openProfileFromUi(const QString& value) {
    const QUuid id(value);
    if (id.isNull() || !profileRepository_) return;
    const auto profiles = profileRepository_->profiles();
    const auto found = std::find_if(profiles.cbegin(), profiles.cend(), [&](const Profile& profile) { return profile.id == id; });
    if (found == profiles.cend()) return;
    qmlSelectedProfileId_ = id;
    if (profilesOverviewTable_) for (int row = 0; row < profilesOverviewTable_->rowCount(); ++row)
        if (profilesOverviewTable_->item(row, 0) && QUuid(profilesOverviewTable_->item(row, 0)->data(Qt::UserRole).toString()) == id) { profilesOverviewTable_->setCurrentCell(row, 0); profilesOverviewTable_->selectRow(row); break; }
    if (workspaceTabs_) for (int i = 0; i < workspaceTabs_->count(); ++i)
        if (QUuid(workspaceTabs_->widget(i)->property("profileId").toString()) == id) { workspaceTabs_->setCurrentIndex(i); break; }
    emit uiDataChanged();
}
QString MainWindow::importServerLinksFromUi(const QString& text) {
    const QUuid profileId = qmlSelectedProfileId_;
    if (profileId.isNull() || !profileRepository_)
        return QStringLiteral("Open a Profile before importing servers.");
    if (text.trimmed().isEmpty())
        return QStringLiteral("Paste one or more share links first.");
    ShareLinkParser parser;
    const auto results = parser.parseMany(text, profileId);
    int count = 0;
    QStringList errors;
    for (qsizetype i = 0; i < results.size(); ++i) {
        const auto& result = results.at(i);
        if (!result.server) {
            errors.append(QStringLiteral("Line %1: %2").arg(i + 1).arg(result.error));
            continue;
        }
        Server server = *result.server;
        const QByteArray key = (server.protocol + QLatin1Char('|') + server.address + QLatin1Char('|') +
            QString::number(server.port) + QLatin1Char('|') + server.settingsJson).toUtf8();
        server.id = QUuid::createUuidV5(profileId, key);
        if (!profileRepository_->saveServer(server)) {
            errors.append(QStringLiteral("Line %1: %2").arg(i + 1).arg(profileRepository_->lastError()));
            continue;
        }
        ++count;
    }
    refreshProfileServers(profileId);
    refreshInstances();
    emit uiDataChanged();
    QString summary = QStringLiteral("Imported %1 server(s).").arg(count);
    if (!errors.isEmpty()) summary += QStringLiteral("\n\n") + errors.join(QLatin1Char('\n'));
    return summary;
}
void MainWindow::addServerFromUi(const QString& type) {
    if (type.compare(QStringLiteral("chain"), Qt::CaseInsensitive) == 0) addServer(QStringLiteral("chain"));
    else addServer(type);
    emit uiDataChanged();
}
} // namespace coredeck
