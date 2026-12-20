#pragma once

#include "core/singbox_adapter.h"
#include "core/singbox_config_builder.h"

#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QSettings>
#include <QtTest>

using namespace coredeck;

SingBoxConfigBuilder verifiedSingBoxLxBuilder();

// the Q_OBJECT declaration directly and emits its meta-object implementation.
