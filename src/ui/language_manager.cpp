#include "ui/language_manager.h"

#include <QCoreApplication>
#include <QDebug>
#include <QStringList>
#include <QLocale>

LanguageManager::LanguageManager(QObject* parent)
    : QObject(parent)
{
}

bool LanguageManager::setLanguage(const QString& requestedLanguage)
{
    QString requested = requestedLanguage.trimmed();
    if (requested.isEmpty())
        requested = QStringLiteral("system");

    const QString normalizedRequest = requested.compare(QStringLiteral("system"), Qt::CaseInsensitive) == 0
        ? QStringLiteral("system") : requested.toLower();
    static const QStringList supported{
        QStringLiteral("system"), QStringLiteral("en"), QStringLiteral("fa"),
        QStringLiteral("ru"), QStringLiteral("zh_cn")
    };
    if (!supported.contains(normalizedRequest))
        return false;

    QString catalog = normalizedRequest;
    if (catalog == QStringLiteral("system")) {
        const QString localeName = QLocale::system().name();
        const QString localeLanguage = localeName.section(QLatin1Char('_'), 0, 1).toLower();
        if (localeLanguage == QStringLiteral("zh"))
            catalog = QStringLiteral("zh_cn");
        else if (supported.contains(localeLanguage))
            catalog = localeLanguage;
        else
            catalog = QStringLiteral("en");
    }

    const QString normalizedCatalog = catalog == QStringLiteral("zh_cn")
        ? QStringLiteral("zh_CN") : catalog;
    if (language_ == normalizedRequest)
        return true;

    if (!translator_.isEmpty())
        QCoreApplication::removeTranslator(&translator_);

    if (normalizedCatalog != QStringLiteral("en")) {
        const QString resource = QStringLiteral(":/i18n/coredeck_%1.qm").arg(normalizedCatalog);
        if (!translator_.load(resource)) {
            qWarning() << "Could not load CoreDeck translation:" << resource;
            language_ = QStringLiteral("en");
            emit languageChanged();
            return false;
        }
        QCoreApplication::installTranslator(&translator_);
    }

    language_ = normalizedRequest;
    emit languageChanged();
    return true;
}
