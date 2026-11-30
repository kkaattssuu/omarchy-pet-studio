#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QSet>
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
    bool enabled() const;
    void clearT3();

    ActivityStore *store = nullptr;
    QTimer inhibitorTimer;
    QTimer scanTimer;
    QFileSystemWatcher watcher;
    QString notificationsDir;
    QSet<QString> seen;
    double startedAt = 0;
    bool firstScan = true;
    bool t3Active = false;
};
