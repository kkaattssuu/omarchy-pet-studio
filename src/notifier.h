#pragma once

#include <QHash>
#include <QObject>
#include <QString>

class ActivityStore;

class DesktopNotifier : public QObject {
    Q_OBJECT
public:
    static constexpr int toastDurationMs = 4000;

    explicit DesktopNotifier(ActivityStore *store, QObject *parent = nullptr);

    bool available() const;
    void notifySession(const QVariantMap &session, const QString &kind);
    void closeForSession(const QString &sessionId);
    void closeAll();

signals:
    void focusRequested(const QString &sessionId);

private slots:
    void actionInvoked(uint notification, const QString &action);
    void notificationClosed(uint notification, uint reason);

private:
    void syncVisibility();
    void playSound(const QString &kind);
    bool shouldSuppress(const QVariantMap &session, const QString &kind) const;

    ActivityStore *store = nullptr;
    QHash<QString, uint> notifications;
    QHash<uint, QString> sessionsByNotification;
    bool busReady = false;
};
