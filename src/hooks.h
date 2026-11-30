#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QVariantMap>

struct HookAgentStatus {
    QString id;
    QString label;
    bool detected = false;
    bool installed = false;
    bool installable = false;
    QString detail;

    QVariantMap toVariant() const;
};

class Hooks {
public:
    static QString normalizeAgent(const QString &id);
    static QString agentLabel(const QString &id);
    static QString omarchyDefaultAgent();
    static bool supportsHooks(const QString &id);
    static QList<HookAgentStatus> statuses();
    static bool install(const QString &agent, QString *error = nullptr);
    static bool uninstall(const QString &agent, QString *error = nullptr);
    static QJsonObject parseHookPayload(const QString &agent, const QJsonObject &payload);
    static QString hookCommand(const QString &agent);
};
