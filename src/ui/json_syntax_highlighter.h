#pragma once

#include <QColor>
#include <QSyntaxHighlighter>

class JsonSyntaxHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
    Q_PROPERTY(QColor keyColor READ keyColor WRITE setKeyColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor stringColor READ stringColor WRITE setStringColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor numberColor READ numberColor WRITE setNumberColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor literalColor READ literalColor WRITE setLiteralColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor punctuationColor READ punctuationColor WRITE setPunctuationColor NOTIFY colorsChanged)

public:
    explicit JsonSyntaxHighlighter(QObject* parent = nullptr);

    QColor keyColor() const { return keyColor_; }
    QColor stringColor() const { return stringColor_; }
    QColor numberColor() const { return numberColor_; }
    QColor literalColor() const { return literalColor_; }
    QColor punctuationColor() const { return punctuationColor_; }

    void setKeyColor(const QColor& color);
    void setStringColor(const QColor& color);
    void setNumberColor(const QColor& color);
    void setLiteralColor(const QColor& color);
    void setPunctuationColor(const QColor& color);

    Q_INVOKABLE void attach(QObject* quickTextDocument);

signals:
    void colorsChanged();

protected:
    void highlightBlock(const QString& text) override;

private:
    QColor keyColor_ = QColor(QStringLiteral("#80A7FF"));
    QColor stringColor_ = QColor(QStringLiteral("#9DD49A"));
    QColor numberColor_ = QColor(QStringLiteral("#F5B86A"));
    QColor literalColor_ = QColor(QStringLiteral("#D99BF0"));
    QColor punctuationColor_ = QColor(QStringLiteral("#8B95A3"));
};
