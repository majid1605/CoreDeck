#include "ui/application_controller.h"

#include <QColor>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>

namespace coredeck {

QVariantMap ApplicationController::getSettings() const {
    QVariantMap settings;
    settings["themeMode"] = themeMode_;
    settings["toolbarVisible"] = toolbarVisible_;
    settings["toolbarStyle"] = toolbarStyle_;
    settings["activeProfileId"] = activeProfileId_;
    return settings;
}

void ApplicationController::setSetting(const QString& key, const QVariant& value) {
    settings_->setValue(key, value);

    if (key == "ui/themeMode") {
        setThemeMode(value.toInt());
    } else if (key == "ui/toolbarVisible") {
        setToolbarVisible(value.toBool());
    } else if (key == "ui/toolbarStyle") {
        setToolbarStyle(value.toInt());
    } else if (key == "activeProfileId") {
        setActiveProfileId(value.toString());
    }
}


QVariantMap ApplicationController::getSettingsFromUi() const {
    return getSettings();
}

void ApplicationController::setSettingFromUi(const QString& key, const QVariant& value) {
    setSetting(key, value);
}

void ApplicationController::setAppearancePreferenceFromUi(const QString& key, const QVariant& value) {
    if (key == QStringLiteral("followSystem")) {
        followSystem_ = value.toBool();
        settings_->setValue(QStringLiteral("followSystem"), followSystem_);
        settings_->remove(QStringLiteral("appearance/followSystem"));
    } else {
        settings_->setValue(QStringLiteral("appearance/") + key, value);
    }
    settings_->sync();
    emitUiDataChanged();
}

void ApplicationController::applyThemeFromUi() {
    settings_->sync();
    emit operationCompleted(true, QStringLiteral("Appearance preferences saved"));
    emitUiDataChanged();
}

void ApplicationController::exportThemeTokensFromUi(const QUrl& fileUrl, const QString& json) {
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : QString();
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8(), &parseError);
    if (path.isEmpty() || parseError.error != QJsonParseError::NoError || !document.isObject()) {
        emit operationCompleted(false, QStringLiteral("Choose a local file and provide a valid theme-token JSON object"));
        return;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        emit operationCompleted(false, QStringLiteral("Unable to export theme tokens: %1").arg(file.errorString()));
        return;
    }
    const QByteArray data = document.toJson(QJsonDocument::Indented);
    if (file.write(data) != data.size() || !file.commit()) {
        emit operationCompleted(false, QStringLiteral("Unable to finish theme-token export: %1").arg(file.errorString()));
        return;
    }
    emit operationCompleted(true, QStringLiteral("Theme tokens exported"));
}

void ApplicationController::importThemeFromUi(const QUrl& fileUrl) {
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : QString();
    if (path.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("Choose a local theme JSON file"));
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        emit operationCompleted(false, QStringLiteral("Unable to read theme file: %1").arg(file.errorString()));
        return;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        emit operationCompleted(false, QStringLiteral("Theme file is not a valid JSON object"));
        return;
    }
    const QSet<QString> allowed = {
        QStringLiteral("background"), QStringLiteral("panel"), QStringLiteral("surface"),
        QStringLiteral("secondarySurface"), QStringLiteral("sunken"), QStringLiteral("code"),
        QStringLiteral("border"), QStringLiteral("borderStrong"), QStringLiteral("rowDivider"),
        QStringLiteral("text"), QStringLiteral("secondaryText"), QStringLiteral("muted"),
        QStringLiteral("success"), QStringLiteral("successSoft"), QStringLiteral("warning"),
        QStringLiteral("warningSoft"), QStringLiteral("danger"), QStringLiteral("dangerSoft"),
        QStringLiteral("backdrop")
    };
    QJsonObject sanitized;
    const QJsonObject input = document.object();
    for (auto it = input.begin(); it != input.end(); ++it) {
        if (!allowed.contains(it.key()) || !it.value().isString()) continue;
        const QColor color(it.value().toString());
        if (!color.isValid()) {
            emit operationCompleted(false, QStringLiteral("Invalid color value for token: %1").arg(it.key()));
            return;
        }
        sanitized.insert(it.key(), color.name(QColor::HexArgb));
    }
    if (sanitized.isEmpty()) {
        emit operationCompleted(false, QStringLiteral("No supported color tokens were found"));
        return;
    }
    settings_->setValue("appearance/customTokensJson",
        QString::fromUtf8(QJsonDocument(sanitized).toJson(QJsonDocument::Compact)));
    settings_->sync();
    emit operationCompleted(true, QStringLiteral("Custom theme tokens imported"));
    emitUiDataChanged();
}


} // namespace coredeck
