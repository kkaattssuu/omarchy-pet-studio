#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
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

    static QString shellIntegrationPath();
    static bool shellIntegrationInstalled();
    static bool installShellIntegration(QString *error = nullptr);
    static bool uninstallShellIntegration(QString *error = nullptr);

    static QStringList omarchyHookEvents();
    static QString omarchyHookPath(const QString &event);
    static bool omarchyHookInstalled(const QString &event);
    static bool installOmarchyHook(const QString &event, QString *error = nullptr);
    static bool uninstallOmarchyHook(const QString &event, QString *error = nullptr);
};
