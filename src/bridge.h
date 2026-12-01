#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>

class ActivityStore;

class GuiBridge : public QObject {
    Q_OBJECT
public:
    explicit GuiBridge(ActivityStore *store, QObject *parent = nullptr);

    void start();

private:
    void pollInhibitors();
    void scanNotifications();
    void scanFile(const QString &path, bool baseline);
    void scanWorkflows();
    void scanLocalModels(bool baseline);
    void scanAgentQuotas(bool baseline);
    void updateDictation();
    bool enabled() const;
    void clearT3();
    void addWorkflowPaths();

    ActivityStore *store = nullptr;
    QTimer inhibitorTimer;
    QTimer scanTimer;
    QFileSystemWatcher watcher;
    QFileSystemWatcher workflowWatcher;
    QString notificationsDir;
    QString agentLocalStatusPath;
    QString usageDir;
    QSet<QString> seen;
    QHash<QString, QString> modelStates;
    QSet<QString> quotaNear;
    QHash<QString, qint64> quotaNotifiedAt;
    double startedAt = 0;
    bool firstScan = true;
    bool firstWorkflowScan = true;
    bool t3Active = false;
    QString lastShareError;
};
