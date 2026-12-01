#pragma once

#include <QDateTime>
#include <QElapsedTimer>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QVariantList>

struct ActivitySession {
    QString id;
    QString agent;
    QString label;
    QString project;
    QString detail;
    QString turn;
    QString window;
    QString state = QStringLiteral("running");
    QString kind = QStringLiteral("agent");
    QString workspace;
    QString branch;
    QString tmuxPane;
    QString herdrTab;
    QString herdrPane;
    QString url;
    QString action;
    qint64 pid = 0;
    qint64 startedAt = 0;
    qint64 updatedAt = 0;
    int exitCode = -1;
    bool unread = false;
    bool external = false;

    int priority() const;
    QString statusText() const;
    QVariantMap toVariant() const;
    QJsonObject toJson() const;
    static ActivitySession fromJson(const QJsonObject &object);
};

class ActivityStore : public QObject {
    Q_OBJECT
public:
    explicit ActivityStore(QObject *parent = nullptr);

    void load();
    bool save() const;

    // Accepts an activity event. Returns true when the visible activity changed.
    bool accept(const QJsonObject &event);

    QVariantList sessions() const;
    QList<ActivitySession> orderedSessions() const;
    int unreadCount() const;
    bool muted() const;
    void setMuted(bool value);

    QString aggregateState() const;
    QString legacyState() const;
    QString animation() const;
    QString statusText() const;
    QJsonObject activityJson() const;
    QJsonObject stateJson() const;
    ActivitySession topFocusTarget() const;
    void flash(const QString &animation);
    void cue(const QString &title, const QString &text, const QString &tint);
    void setListening(bool value);
    bool listening() const { return isListening; }

    bool markRead(const QString &id);
    bool dismiss(const QString &id);
    bool clearRead();
    ActivitySession session(const QString &id) const;
    void setWindow(const QString &id, const QString &window);
    void setTransientAnimation(const QString &animation);

    static QString statePath();
    static QString legacyStateFor(const QString &state);
    static QString stateForEvent(const QString &event);

signals:
    void changed();
    void notify(const QVariantMap &session, const QString &kind);

private:
    void prune();

    QHash<QString, ActivitySession> sessionMap;
    bool isMuted = false;
    bool isListening = false;
    QString cueTitle;
    QString cueText;
    QString cueTint;
    qint64 cueAt = 0;
    QString transientAnimation;
    QTimer transientTimer;
    QElapsedTimer clock;
};
