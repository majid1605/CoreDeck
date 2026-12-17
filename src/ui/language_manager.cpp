#include "ui/language_manager.h"

#include <QCoreApplication>
#include <QDebug>
#include <QStringList>

LanguageManager::LanguageManager(QObject* parent)
    : QObject(parent)
{
}

bool LanguageManager::setLanguage(const QString& requestedLanguage)
{
    const QString code = requestedLanguage.trimmed().toLower();
    static const QStringList supported{
        QStringLiteral("en"), QStringLiteral("fa"),
        QStringLiteral("ru"), QStringLiteral("zh_cn")
    };
    if (!supported.contains(code))
        return false;

    const QString normalized = code == QStringLiteral("zh_cn")
        ? QStringLiteral("zh_CN") : code;
    if (language_ == normalized)
        return true;

    if (!translator_.isEmpty())
        QCoreApplication::removeTranslator(&translator_);

    if (normalized != QStringLiteral("en")) {
        const QString resource = QStringLiteral(":/i18n/coredeck_%1.qm").arg(normalized);
        if (!translator_.load(resource)) {
            qWarning() << "Could not load CoreDeck translation:" << resource;
            language_ = QStringLiteral("en");
            emit languageChanged();
            return false;
        }
        QCoreApplication::installTranslator(&translator_);
    }

    language_ = normalized;
    emit languageChanged();
    return true;
}
