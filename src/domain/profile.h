#pragma once
#include <QUuid>
#include <QString>
#include <QDateTime>
namespace coredeck {
struct Profile { QUuid id{QUuid::createUuid()}; QString name; QString dnsJson; QString routingRulesJson; };
struct Server {
    QUuid id{QUuid::createUuid()};
    QUuid profileId;
    QUuid subscriptionId;
    QString name;
    QString protocol;
    QString address;
    quint16 port{0};
    QString settingsJson;
    bool enabled{true};
    int sortOrder{0};
    bool pinned{false};
    int pinnedOrder{0};
    QString tcpTestResult{QStringLiteral("—")};
    QString realTestResult{QStringLiteral("—")};
    QString speedTestResult{QStringLiteral("—")};
    qint64 tcpLatencyMs{-1};
    qint64 realLatencyMs{-1};
    double downloadSpeedMbps{-1.0};
    QString lastTestedAtUtc;
    QString tcpTestStatus;
    QString realTestStatus;
    QString speedTestStatus;
    QString tcpTestedAtUtc;
    QString realTestedAtUtc;
    QString speedTestedAtUtc;
    // False only when an encrypted settings_json value could not be opened.
    // Prevents read-modify-write UI actions from replacing unreadable credentials.
    bool credentialsReadable{true};
};
struct ServerTestHistory {
    qint64 id{0};
    QUuid serverId;
    QString mode;
    QString status;
    QString result;
    double metric{-1.0};
    QString testedAtUtc;
};
struct Subscription {
    QUuid id{QUuid::createUuid()};
    QUuid profileId;
    QString name;
    QString url;
    bool enabled{true};
    int updateIntervalMinutes{360};
    QString lastUpdatedUtc;
};
} // namespace coredeck
