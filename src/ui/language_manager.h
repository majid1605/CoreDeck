#pragma once

#include <QObject>
#include <QString>
#include <QTranslator>

class LanguageManager final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString language READ language NOTIFY languageChanged)

public:
    explicit LanguageManager(QObject* parent = nullptr);
    QString language() const { return language_; }
    Q_INVOKABLE bool setLanguage(const QString& language);

signals:
    void languageChanged();

private:
    QTranslator translator_;
    QString language_{QStringLiteral("en")};
};
