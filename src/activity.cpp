#include "activity.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <algorithm>

namespace {
constexpr int kMaxSessions = 64;
constexpr qint64 kReadyLifetimeMs = 30 * 60 * 1000;
constexpr qint64 kActiveLifetimeMs = 60 * 60 * 1000;
constexpr int kTransientMs = 1300;

bool systemDndActive()
{
    if (!QSettings().value("notifications/respectSystemDnd", true).toBool())
        return false;
    const auto state = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    QFile file(QDir(state.isEmpty() ? QDir::homePath() + "/.local/state" : state)
                   .filePath("omarchy/notifications/quiet.json"));
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const auto object = QJsonDocument::fromJson(file.read(64 * 1024)).object();
    return object.value("dnd").toBool() || object.value("enabled").toBool();
}

QString nowText(qint64 updatedAt) {
    const qint64 seconds = qMax<qint64>(0, (QDateTime::currentMSecsSinceEpoch() - updatedAt) / 1000);
    if (seconds < 60)
        return QStringLiteral("%1s").arg(seconds);
    if (seconds < 3600)
        return QStringLiteral("%1m").arg(seconds / 60);
    return QStringLiteral("%1h").arg(seconds / 3600);
}
}

int ActivitySession::priority() const
{
    if (state == "waiting")
        return 6;
    if (state == "blocked")
        return 5;
    if (state == "ready")
        return 4;
    if (state == "unknown")
        return 3;
    if (state == "review")
        return 2;
    if (state == "running")
        return 1;
    return 0;
}

QString ActivitySession::statusText() const
{
    if (state == "waiting")
        return QStringLiteral("Needs input");
    if (state == "blocked") {
        if (kind == "job" || kind == "remote" || kind == "ci" || kind == "model")
            return QStringLiteral("Failed");
        return QStringLiteral("Blocked");
    }
    if (state == "ready") {
        if (kind == "ci")
            return QStringLiteral("Passed");
        if (kind == "job" || kind == "remote")
            return QStringLiteral("Done");
        return QStringLiteral("Ready");
    }
    if (state == "unknown")
        return QStringLiteral("Unknown");
    if (state == "review")
        return QStringLiteral("Review");
    if (state == "running")
        return QStringLiteral("Running");
    return QStringLiteral("Idle");
}

QVariantMap ActivitySession::toVariant() const
{
    return {
        {"id", id},
        {"agent", agent},
        {"label", label.isEmpty() ? agent : label},
        {"project", project},
        {"detail", detail},
        {"state", state},
        {"status", statusText()},
        {"kind", kind},
        {"turn", turn},
        {"window", window},
        {"workspace", workspace},
        {"branch", branch},
        {"tmuxPane", tmuxPane},
        {"herdrTab", herdrTab},
        {"herdrPane", herdrPane},
        {"url", url},
        {"action", action},
        {"exitCode", exitCode},
        {"pid", pid},
        {"unread", unread},
        {"external", external},
        {"startedAt", startedAt},
        {"updatedAt", updatedAt},
        {"age", nowText(updatedAt)},
        {"priority", priority()},
    };
}

QJsonObject ActivitySession::toJson() const
{
    QJsonObject object{
        {"id", id}, {"agent", agent}, {"label", label}, {"project", project},
        {"detail", detail}, {"state", state}, {"turn", turn}, {"window", window},
        {"kind", kind}, {"workspace", workspace}, {"branch", branch},
        {"tmuxPane", tmuxPane}, {"herdrTab", herdrTab}, {"herdrPane", herdrPane},
        {"url", url}, {"action", action}, {"exitCode", exitCode},
        {"pid", static_cast<double>(pid)}, {"unread", unread}, {"external", external},
        {"startedAt", static_cast<double>(startedAt)}, {"updatedAt", static_cast<double>(updatedAt)},
    };
    return object;
}

ActivitySession ActivitySession::fromJson(const QJsonObject &object)
{
    ActivitySession session;
    session.id = object.value("id").toString();
    session.agent = object.value("agent").toString();
    session.label = object.value("label").toString();
    session.project = object.value("project").toString();
    session.detail = object.value("detail").toString();
    session.state = object.value("state").toString("running");
    session.turn = object.value("turn").toString();
    session.window = object.value("window").toString();
    session.kind = object.value("kind").toString(QStringLiteral("agent"));
    session.workspace = object.value("workspace").toString();
    session.branch = object.value("branch").toString();
    session.tmuxPane = object.value("tmuxPane").toString();
    session.herdrTab = object.value("herdrTab").toString();
    session.herdrPane = object.value("herdrPane").toString();
    session.url = object.value("url").toString();
    session.action = object.value("action").toString();
    session.exitCode = object.value("exitCode").toInt(-1);
    session.pid = static_cast<qint64>(object.value("pid").toDouble());
    session.unread = object.value("unread").toBool();
    session.external = object.value("external").toBool();
    session.startedAt = static_cast<qint64>(object.value("startedAt").toDouble());
    session.updatedAt = static_cast<qint64>(object.value("updatedAt").toDouble());
    return session;
}

ActivityStore::ActivityStore(QObject *parent) : QObject(parent)
{
    clock.start();
    transientTimer.setSingleShot(true);
    connect(&transientTimer, &QTimer::timeout, this, [this] {
        if (transientAnimation.isEmpty())
            return;
        transientAnimation.clear();
        emit changed();
    });
}

QString ActivityStore::statePath()
{
    const auto state = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    return QDir(state.isEmpty() ? QDir::homePath() + "/.local/state" : state)
        .filePath("omarchy-pet-studio/activity.json");
}

QString ActivityStore::legacyStateFor(const QString &state)
{
    if (state == "waiting" || state == "review" || state == "running")
        return state;
    return QStringLiteral("idle");
}

QString ActivityStore::stateForEvent(const QString &event)
{
    if (event == "waiting" || event == "permission" || event == "needs-input")
        return "waiting";
    if (event == "blocked" || event == "failed" || event == "error")
        return "blocked";
    if (event == "ready" || event == "complete" || event == "finished")
        return "ready";
    if (event == "review" || event == "checking")
        return "review";
    if (event == "working" || event == "resume" || event == "running")
        return "running";
    if (event == "unknown" || event == "disconnected" || event == "unknown-outcome")
        return "unknown";
    return {};
}

void ActivityStore::load()
{
    QFile file(statePath());
    if (!file.open(QIODevice::ReadOnly))
        return;
    const auto document = QJsonDocument::fromJson(file.read(512 * 1024));
    const auto object = document.object();
    isMuted = object.value("muted").toBool();
    for (const auto &value : object.value("sessions").toArray()) {
        auto session = ActivitySession::fromJson(value.toObject());
        if (session.id.isEmpty() || session.state.isEmpty())
            continue;
        if (sessionMap.size() >= kMaxSessions)
            break;
        sessionMap.insert(session.id, session);
    }
    prune();
}

bool ActivityStore::save() const
{
    const auto path = statePath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    QJsonObject root{{"version", 1}, {"muted", isMuted}, {"sessions", QJsonArray()}};
    auto array = root.value("sessions").toArray();
    for (const auto &session : orderedSessions())
        array.append(session.toJson());
    root["sessions"] = array;
    file.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    return file.commit();
}

bool ActivityStore::accept(const QJsonObject &event)
{
    auto id = event.value("session").toString(event.value("id").toString());
    if (id.isEmpty() || id.size() > 256)
        return false;
    auto activity = event.value("activity").toString();
    if (activity.isEmpty())
        activity = event.value("event").toString();
    if (activity.isEmpty())
        return false;

    const auto turn = event.value("turn").toString().left(256);
    const bool expired = [this] {
        const auto before = sessionMap.size();
        prune();
        return before != sessionMap.size();
    }();

    auto existing = sessionMap.find(id);
    const bool known = existing != sessionMap.end();
    if (known && activity != "working" && activity != "resume" && !turn.isEmpty()
        && !existing->turn.isEmpty() && turn != existing->turn) {
        if (expired)
            emit changed();
        return false;
    }

    if (activity == "clear" || activity == "dismiss") {
        const bool removed = sessionMap.remove(id) > 0;
        if (removed) {
            transientAnimation.clear();
            transientTimer.stop();
            save();
            emit changed();
        }
        return removed;
    }

    const auto state = stateForEvent(activity);
    if (state.isEmpty())
        return false;

    ActivitySession session;
    if (known) {
        session = existing.value();
    } else {
        if (sessionMap.size() >= kMaxSessions) {
            auto oldest = sessionMap.begin();
            for (auto it = sessionMap.begin(); it != sessionMap.end(); ++it)
                if (it->updatedAt < oldest->updatedAt)
                    oldest = it;
            sessionMap.erase(oldest);
        }
        session.id = id;
        const auto separator = id.indexOf(':');
        session.agent = separator > 0 ? id.left(separator) : id;
        session.startedAt = QDateTime::currentMSecsSinceEpoch();
    }

    const bool previousUnread = session.unread;
    const auto previousState = session.state;

    const auto agent = event.value("agent").toString();
    if (!agent.isEmpty())
        session.agent = agent.left(40);
    const auto label = event.value("label").toString();
    if (!label.isEmpty())
        session.label = label.left(80);
    if (session.label.isEmpty())
        session.label = session.agent;
    const auto project = event.value("project").toString();
    if (!project.isEmpty())
        session.project = project.left(80);
    const auto detail = event.value("detail").toString();
    if (!detail.isEmpty())
        session.detail = detail.left(140);
    else if (state != previousState) {
        if (state == "waiting")
            session.detail = QStringLiteral("Needs input");
        else if (state == "ready")
            session.detail = QStringLiteral("Turn finished");
        else if (state == "blocked")
            session.detail = QStringLiteral("Task failed");
        else if (state == "unknown")
            session.detail = QStringLiteral("Outcome unknown");
        else
            session.detail.clear();
    }
    const auto window = event.value("window").toString();
    if (!window.isEmpty())
        session.window = window;
    const auto pid = static_cast<qint64>(event.value("pid").toDouble());
    if (pid > 0)
        session.pid = pid;
    if (event.contains("external"))
        session.external = event.value("external").toBool();
    if (!turn.isEmpty())
        session.turn = turn;
    const auto eventKind = event.value("kind").toString();
    if (!eventKind.isEmpty())
        session.kind = eventKind.left(24);
    const auto workspace = event.value("workspace").toString();
    if (!workspace.isEmpty())
        session.workspace = workspace.left(32);
    const auto branch = event.value("branch").toString();
    if (!branch.isEmpty())
        session.branch = branch.left(80);
    const auto tmuxPane = event.value("tmuxPane").toString();
    if (!tmuxPane.isEmpty())
        session.tmuxPane = tmuxPane.left(64);
    const auto herdrTab = event.value("herdrTab").toString();
    if (!herdrTab.isEmpty())
        session.herdrTab = herdrTab.left(64);
    const auto herdrPane = event.value("herdrPane").toString();
    if (!herdrPane.isEmpty())
        session.herdrPane = herdrPane.left(64);
    if (event.contains("url")) {
        const auto url = event.value("url").toString();
        if (url.startsWith("http://") || url.startsWith("https://"))
            session.url = url.left(2048);
    }
    const auto action = event.value("action").toString();
    if (!action.isEmpty())
        session.action = action.left(64);
    if (event.contains("exitCode"))
        session.exitCode = event.value("exitCode").toInt(-1);

    session.state = state;
    session.updatedAt = QDateTime::currentMSecsSinceEpoch();
    if (state == "ready" || state == "blocked" || state == "unknown") {
        session.unread = true;
    } else if (state == "waiting") {
        session.unread = true;
    } else {
        session.unread = false;
    }
    if (state == "running" && (previousState == "ready" || previousState == "blocked"
                               || previousState == "waiting" || previousState == "review")) {
        session.startedAt = session.updatedAt;
        session.detail.clear();
    }
    if (state == "ready")
        setTransientAnimation(QStringLiteral("jumping"));
    else if (state == "blocked")
        setTransientAnimation(QStringLiteral("failed"));

    sessionMap.insert(id, session);
    prune();
    save();

    const auto changedSession = sessionMap.value(id);
    QString kind;
    if (state == "waiting" && (!previousUnread || previousState != "waiting"))
        kind = "waiting";
    else if (state == "ready" && previousState != "ready")
        kind = "ready";
    else if (state == "blocked" && previousState != "blocked")
        kind = "blocked";
    else if (state == "unknown" && previousState != "unknown")
        kind = "unknown";

    emit changed();
    if (!kind.isEmpty())
        emit notify(changedSession.toVariant(), kind);
    return true;
}

void ActivityStore::prune()
{
    const auto now = QDateTime::currentMSecsSinceEpoch();
    QList<QString> remove;
    for (auto it = sessionMap.cbegin(); it != sessionMap.cend(); ++it) {
        const auto age = now - it->updatedAt;
        const auto limit = (it->state == "ready" || it->state == "blocked"
                            || it->state == "unknown")
            ? kReadyLifetimeMs
            : kActiveLifetimeMs;
        if (it->updatedAt <= 0 || age > limit)
            remove.append(it.key());
    }
    for (const auto &id : remove)
        sessionMap.remove(id);
}

QList<ActivitySession> ActivityStore::orderedSessions() const
{
    auto list = sessionMap.values();
    std::sort(list.begin(), list.end(), [](const ActivitySession &a, const ActivitySession &b) {
        if (a.priority() != b.priority())
            return a.priority() > b.priority();
        if (a.unread != b.unread)
            return a.unread;
        return a.updatedAt > b.updatedAt;
    });
    return list;
}

QVariantList ActivityStore::sessions() const
{
    QVariantList list;
    for (const auto &session : orderedSessions())
        list.append(session.toVariant());
    return list;
}

int ActivityStore::unreadCount() const
{
    int count = 0;
    for (const auto &session : sessionMap)
        if (session.unread)
            ++count;
    return count;
}

bool ActivityStore::muted() const
{
    return isMuted;
}

void ActivityStore::setMuted(bool value)
{
    if (isMuted == value)
        return;
    isMuted = value;
    save();
    emit changed();
}

QString ActivityStore::aggregateState() const
{
    QString best = "idle";
    int priority = 0;
    for (const auto &session : sessionMap) {
        if (session.priority() > priority) {
            priority = session.priority();
            best = session.state;
        }
    }
    return best;
}

QString ActivityStore::legacyState() const
{
    return legacyStateFor(aggregateState());
}

QString ActivityStore::animation() const
{
    if (!transientAnimation.isEmpty())
        return transientAnimation;
    const auto state = aggregateState();
    if (state == "unknown")
        return QStringLiteral("waiting");
    if (state == "waiting" || state == "review" || state == "running")
        return state;
    return {};
}

QString ActivityStore::statusText() const
{
    const auto state = aggregateState();
    if (state == "waiting")
        return QStringLiteral("Needs input");
    if (state == "blocked")
        return QStringLiteral("Blocked");
    if (state == "ready")
        return QStringLiteral("Ready");
    if (state == "unknown")
        return QStringLiteral("Outcome unknown");
    if (state == "review")
        return QStringLiteral("Review");
    if (state == "running")
        return QStringLiteral("Running");
    return QStringLiteral("Idle");
}

ActivitySession ActivityStore::topFocusTarget() const
{
    const auto ordered = orderedSessions();
    for (const auto &session : ordered)
        if (session.unread)
            return session;
    return ordered.isEmpty() ? ActivitySession() : ordered.first();
}

void ActivityStore::flash(const QString &animation)
{
    setTransientAnimation(animation);
    emit changed();
}

void ActivityStore::cue(const QString &title, const QString &text, const QString &tint)
{
    cueTitle = title.left(80);
    cueText = text.left(140);
    cueTint = tint;
    cueAt = QDateTime::currentMSecsSinceEpoch();
    setTransientAnimation(QStringLiteral("jumping"));
    emit changed();
}

void ActivityStore::setListening(bool value)
{
    if (isListening == value)
        return;
    isListening = value;
    emit changed();
}

QJsonObject ActivityStore::activityJson() const
{
    QJsonArray list;
    for (const auto &session : orderedSessions())
        list.append(QJsonObject::fromVariantMap(session.toVariant()));
    QJsonObject cue;
    if (cueAt > 0 && QDateTime::currentMSecsSinceEpoch() - cueAt < 4000) {
        cue = {{"title", cueTitle}, {"text", cueText}, {"tint", cueTint},
               {"at", static_cast<double>(cueAt)}};
    }
    return {
        {"animation", animation()},
        {"state", legacyState()},
        {"aggregate", aggregateState()},
        {"status", statusText()},
        {"sessions", list},
        {"unreadCount", unreadCount()},
        {"muted", isMuted},
        {"dnd", systemDndActive()},
        {"listening", isListening},
        {"cue", cue},
    };
}

QJsonObject ActivityStore::stateJson() const
{
    QJsonArray list;
    for (const auto &session : orderedSessions())
        list.append(session.toJson());
    return {{"version", 1}, {"muted", isMuted}, {"sessions", list}};
}

bool ActivityStore::markRead(const QString &id)
{
    auto it = sessionMap.find(id);
    if (it == sessionMap.end() || !it->unread)
        return false;
    it->unread = false;
    save();
    emit changed();
    return true;
}

bool ActivityStore::dismiss(const QString &id)
{
    if (sessionMap.remove(id) <= 0)
        return false;
    save();
    emit changed();
    return true;
}

bool ActivityStore::clearRead()
{
    const auto before = sessionMap.size();
    sessionMap.removeIf([](const auto &entry) {
        return !entry.value().unread
            && (entry.value().state == "ready" || entry.value().state == "blocked"
                || entry.value().state == "unknown");
    });
    if (sessionMap.size() == before)
        return false;
    save();
    emit changed();
    return true;
}

ActivitySession ActivityStore::session(const QString &id) const
{
    return sessionMap.value(id);
}

void ActivityStore::setWindow(const QString &id, const QString &window)
{
    auto it = sessionMap.find(id);
    if (it == sessionMap.end() || it->window == window)
        return;
    it->window = window;
    save();
    emit changed();
}

void ActivityStore::setTransientAnimation(const QString &animation)
{
    transientAnimation = animation;
    transientTimer.start(kTransientMs);
}
