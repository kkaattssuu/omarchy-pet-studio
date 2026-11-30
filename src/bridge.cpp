#include "bridge.h"

#include "activity.h"
#include "hyprland.h"

#include <QProcess>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>

namespace {
const QStringList kAgents{
    "t3 code", "t3code", "hermes", "orca", "cursor", "codex", "claude",
    "antigravity", "opencode", "amp", "copilot", "gemini", "kilo", "crush",
    "devin", "qwen", "kimi"
};

QString slug(const QString &value)
{
    auto out = value.toLower().trimmed();
    out.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), "-");
    out.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    return out.left(40);
}

bool knownApp(const QString &app)
{
    const auto lower = app.toLower();
    for (const auto &agent : kAgents)
        if (lower.contains(agent))
            return true;
    return false;
}

QString classify(const QString &text)
{
    const auto lower = text.toLower();
    if (lower.contains("needs input") || lower.contains("need input")
        || lower.contains("needs your") || lower.contains("permission")
        || lower.contains("approval") || lower.contains("waiting for")
        || lower.contains("question") || lower.contains("action required"))
        return "waiting";
    if (lower.contains("fail") || lower.contains("error") || lower.contains("blocked")
        || lower.contains("crash"))
        return "blocked";
    if (lower.contains("finish") || lower.contains("complete") || lower.contains("done")
        || lower.contains("ready") || lower.contains("background task"))
        return "ready";
    if (lower.contains("started") || lower.contains("working") || lower.contains("running")
        || lower.contains("thinking"))
        return "running";
    return {};
}

QString labelFor(const QString &app)
{
    const auto lower = app.toLower();
    if (lower.contains("t3"))
        return QStringLiteral("T3 Code");
    if (lower.contains("hermes"))
        return QStringLiteral("Hermes");
    if (lower.contains("orca"))
        return QStringLiteral("Orca");
    if (lower.contains("cursor"))
        return QStringLiteral("Cursor");
    if (lower.contains("codex"))
        return QStringLiteral("Codex");
    if (lower.contains("claude"))
        return QStringLiteral("Claude Code");
    if (lower.contains("antigravity"))
        return QStringLiteral("Antigravity");
    if (lower.contains("opencode"))
        return QStringLiteral("OpenCode");
    return app.left(40);
}
}

GuiBridge::GuiBridge(ActivityStore *store, QObject *parent)
    : QObject(parent), store(store)
{
    notificationsDir = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation)
        + "/omarchy/notifications";
    startedAt = QDateTime::currentMSecsSinceEpoch() / 1000.0;

    inhibitorTimer.setInterval(4000);
    connect(&inhibitorTimer, &QTimer::timeout, this, &GuiBridge::pollInhibitors);
    scanTimer.setInterval(4000);
    connect(&scanTimer, &QTimer::timeout, this, &GuiBridge::scanNotifications);
    connect(&watcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &path) {
        if (!enabled())
            return;
        scanFile(path, false);
        if (!watcher.files().contains(path) && QFile::exists(path))
            watcher.addPath(path);
    });
    connect(&watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        if (!enabled())
            return;
        for (const auto &name : {QStringLiteral("live.json"), QStringLiteral("history.json")}) {
            const auto path = notificationsDir + "/" + name;
            if (QFile::exists(path) && !watcher.files().contains(path))
                watcher.addPath(path);
        }
        scanNotifications();
    });
}

bool GuiBridge::enabled() const
{
    return QSettings().value("notifications/watchDesktopApps", true).toBool();
}

void GuiBridge::start()
{
    if (!watcher.directories().contains(notificationsDir) && QDir(notificationsDir).exists())
        watcher.addPath(notificationsDir);
    for (const auto &name : {QStringLiteral("live.json"), QStringLiteral("history.json")}) {
        const auto path = notificationsDir + "/" + name;
        if (QFile::exists(path))
            watcher.addPath(path);
    }
    pollInhibitors();
    scanNotifications();
    inhibitorTimer.start();
    scanTimer.start();
}

void GuiBridge::clearT3()
{
    if (!t3Active)
        return;
    t3Active = false;
    store->accept({{"session", "gui:t3-code"}, {"activity", "clear"}});
}

void GuiBridge::pollInhibitors()
{
    if (!enabled()) {
        clearT3();
        return;
    }
    QProcess process;
    process.start(QStringLiteral("systemd-inhibit"),
                  {QStringLiteral("--list"), QStringLiteral("--no-pager")});
    if (!process.waitForFinished(1200)) {
        process.kill();
        return;
    }
    const auto output = QString::fromUtf8(process.readAllStandardOutput());
    bool active = false;
    for (const auto &line : output.split('\n')) {
        if (line.contains("T3 Code", Qt::CaseInsensitive)
            && line.contains("agent", Qt::CaseInsensitive))
            active = true;
    }

    if (active && !t3Active) {
        t3Active = true;
        store->accept({
            {"session", "gui:t3-code"}, {"activity", "working"}, {"agent", "t3-code"},
            {"label", "T3 Code"}, {"project", "Agents active"}, {"detail", "Session in progress"},
            {"external", true},
        });
    } else if (!active && t3Active) {
        t3Active = false;
        store->accept({
            {"session", "gui:t3-code"}, {"activity", "ready"}, {"agent", "t3-code"},
            {"label", "T3 Code"}, {"project", "Desktop"}, {"detail", "Agents finished"},
            {"external", true},
        });
    }
}

void GuiBridge::scanNotifications()
{
    if (!enabled())
        return;
    scanFile(notificationsDir + "/live.json", firstScan);
    scanFile(notificationsDir + "/history.json", firstScan);
    firstScan = false;
}

void GuiBridge::scanFile(const QString &path, bool baseline)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const auto document = QJsonDocument::fromJson(file.read(512 * 1024));
    if (!document.isArray())
        return;
    const auto threshold = startedAt - 3.0;
    for (const auto &value : document.array()) {
        const auto entry = value.toObject();
        const auto key = entry.value("key").toString();
        if (key.isEmpty() || seen.contains(key))
            continue;
        seen.insert(key);
        const double timestamp = entry.value("ts").toDouble();
        if (baseline && timestamp > 0 && timestamp < threshold)
            continue;
        const auto app = entry.value("app").toString();
        if (app.contains("Pet Studio", Qt::CaseInsensitive)
            || app.contains("omarchy-pet-studio", Qt::CaseInsensitive))
            continue;
        const auto summary = entry.value("summary").toString();
        const auto body = entry.value("body").toString();
        const auto haystack = app + " " + summary;
        if (!knownApp(haystack))
            continue;
        const auto state = classify(summary + " " + body);
        if (state.isEmpty())
            continue;
        auto source = entry.value("source").toString();
        if (source.isEmpty())
            source = entry.value("groupKey").toString();
        source.remove(QRegularExpression(QStringLiteral("^web:")));
        if (source.startsWith("app:"))
            source.clear();
        const auto label = labelFor(haystack);
        const auto agent = slug(label);
        QString detail = summary;
        if (!body.isEmpty() && detail != body)
            detail += QStringLiteral(" · ") + body;
        store->accept({
            {"session", "gui:" + agent}, {"activity", state}, {"agent", agent},
            {"label", label}, {"project", source.left(80)}, {"detail", detail.left(140)},
            {"external", true},
        });
    }
}
