#pragma once
#include <QFile>
#include <QObject>
#include <QSettings>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>

class FileReader : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    Q_INVOKABLE QString value(const QString &key, const QString &fallback) const { return QSettings().value("deck/" + key, fallback).toString(); }
    Q_INVOKABLE void setValue(const QString &key, const QString &v) { QSettings().setValue("deck/" + key, v); }
    Q_INVOKABLE bool write(const QUrl &url, const QString &text) const
    {
        QFile f(url.toLocalFile());
        return f.open(QIODevice::WriteOnly) && f.write(text.toUtf8()) >= 0;
    }
    // port 0 switches the system proxy off
    Q_INVOKABLE QString setSystemProxy(int port, int httpPort = 0)
    {
        const QString p = QString::number(port), hp = QString::number(httpPort ? httpPort : port);
        bool done = false;
        if (!QStandardPaths::findExecutable("gsettings").isEmpty()) {
            const auto g = [](const QStringList &a) { return QProcess::execute("gsettings", a) == 0; };
            done = g({"set", "org.gnome.system.proxy", "mode", port ? "manual" : "none"});
            if (port) for (const char *kind : {"http", "https", "socks"}) {
                const QString schema = QString("org.gnome.system.proxy.%1").arg(kind);
                g({"set", schema, "host", "127.0.0.1"});
                g({"set", schema, "port", QString(kind) == "socks" ? p : hp});
            }
        }
        for (const char *tool : {"kwriteconfig6", "kwriteconfig5"}) {
            if (QStandardPaths::findExecutable(tool).isEmpty()) continue;
            const auto k = [tool](const QString &key, const QString &v) { return QProcess::execute(tool, {"--file", "kioslaverc", "--group", "Proxy Settings", "--key", key, v}) == 0; };
            done = k("ProxyType", port ? "1" : "0") || done;
            if (port) { k("httpProxy", "http://127.0.0.1 " + hp); k("httpsProxy", "http://127.0.0.1 " + hp); k("socksProxy", "socks://127.0.0.1 " + p); }
            break;
        }
        if (done) QSettings().setValue("deck/systemProxyPort", port);
        return done ? (port ? "System proxy set to 127.0.0.1:" + p : QString("System proxy turned off"))
                    : QString("No GNOME (gsettings) or KDE (kwriteconfig) tool found; set the proxy manually.");
    }
    Q_INVOKABLE bool darkTheme() const { return QSettings().value("ui/dark", true).toBool(); }
    Q_INVOKABLE void setDarkTheme(bool dark) { QSettings().setValue("ui/dark", dark); }
    Q_INVOKABLE QString read(const QUrl &url) const
    {
        QFile f(url.toLocalFile());
        if (!f.open(QIODevice::ReadOnly) || f.size() > 2 * 1024 * 1024)
            return {};
        return QString::fromUtf8(f.readAll());
    }
};
