#include "json_syntax_highlighter.h"

#include <QQuickTextDocument>
#include <QRegularExpression>
#include <QTextCharFormat>
#include <QTextDocument>

JsonSyntaxHighlighter::JsonSyntaxHighlighter(QObject* parent)
    : QSyntaxHighlighter(parent) {
}

void JsonSyntaxHighlighter::setKeyColor(const QColor& color) {
    if (keyColor_ == color) return;
    keyColor_ = color;
    rehighlight();
    emit colorsChanged();
}

void JsonSyntaxHighlighter::setStringColor(const QColor& color) {
    if (stringColor_ == color) return;
    stringColor_ = color;
    rehighlight();
    emit colorsChanged();
}

void JsonSyntaxHighlighter::setNumberColor(const QColor& color) {
    if (numberColor_ == color) return;
    numberColor_ = color;
    rehighlight();
    emit colorsChanged();
}

void JsonSyntaxHighlighter::setLiteralColor(const QColor& color) {
    if (literalColor_ == color) return;
    literalColor_ = color;
    rehighlight();
    emit colorsChanged();
}

void JsonSyntaxHighlighter::setPunctuationColor(const QColor& color) {
    if (punctuationColor_ == color) return;
    punctuationColor_ = color;
    rehighlight();
    emit colorsChanged();
}

void JsonSyntaxHighlighter::attach(QObject* quickTextDocument) {
    auto* quickDocument = qobject_cast<QQuickTextDocument*>(quickTextDocument);
    if (!quickDocument) return;
    QTextDocument* document = quickDocument->textDocument();
    if (document && this->document() != document)
        setDocument(document);
}

void JsonSyntaxHighlighter::highlightBlock(const QString& text) {
    const auto applyPattern = [this, &text](const QRegularExpression& expression, const QColor& color) {
        QTextCharFormat format;
        format.setForeground(color);
        auto matches = expression.globalMatch(text);
        while (matches.hasNext()) {
            const auto match = matches.next();
            setFormat(match.capturedStart(), match.capturedLength(), format);
        }
    };

    static const QRegularExpression punctuation(QStringLiteral(R"([{}\[\],:])"));
    static const QRegularExpression strings(QStringLiteral(R"("(?:\\.|[^"\\])*")"));
    static const QRegularExpression keys(QStringLiteral(R"("(?:\\.|[^"\\])*"(?=\s*:))"));
    static const QRegularExpression numbers(QStringLiteral(R"(-?(?:0|[1-9]\d*)(?:\.\d+)?(?:[eE][+-]?\d+)?)"));
    static const QRegularExpression literals(QStringLiteral(R"(\b(?:true|false|null)\b)"));

    applyPattern(punctuation, punctuationColor_);
    applyPattern(numbers, numberColor_);
    applyPattern(literals, literalColor_);
    applyPattern(strings, stringColor_);
    applyPattern(keys, keyColor_);
}
