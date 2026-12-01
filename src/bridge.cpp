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
#include <QFileInfo>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>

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

QString stateHome()
{
    const auto state = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    return state.isEmpty() ? QDir::homePath() + "/.local/state" : state;
}

QString modelState(const QJsonValue &value)
{
    if (value.isString())
        return value.toString().toLower();
    const auto object = value.toObject();
    for (const auto &key : {QStringLiteral("state"), QStringLiteral("status"), QStringLiteral("phase")}) {
        const auto text = object.value(key).toString();
        if (!text.isEmpty())
            return text.toLower();
    }
    if (object.value("failed").toBool())
        return QStringLiteral("failed");
    if (object.value("ready").toBool() || object.value("downloaded").toBool()
        || object.value("running").toBool())
        return QStringLiteral("ready");
    if (object.value("progress").toDouble(-1) >= 100)
        return QStringLiteral("ready");
    return {};
}

bool readyState(const QString &state)
{
    return state == "ready" || state == "running" || state == "loaded"
        || state == "complete" || state == "completed" || state == "downloaded"
        || state == "done" || state == "available";
}

bool failedState(const QString &state)
{
    return state == "failed" || state == "error" || state == "blocked"
        || state == "cancelled" || state == "canceled";
}

double percentValue(const QJsonValue &value)
{
    const auto object = value.toObject();
    for (const auto &key : {QStringLiteral("percent"), QStringLiteral("usedPercent"),
                            QStringLiteral("usagePercent"), QStringLiteral("used_percent"),
                            QStringLiteral("usage"), QStringLiteral("used")}) {
        const auto candidate = object.value(key);
        if (candidate.isDouble())
            return candidate.toDouble();
        if (candidate.isString()) {
            bool ok = false;
            const auto number = candidate.toString().remove('%').toDouble(&ok);
            if (ok)
                return number;
        }
    }
    const auto used = object.value("used").toDouble(-1);
    const auto limit = object.value("limit").toDouble(-1);
    if (used >= 0 && limit > 0)
        return used * 100.0 / limit;
    const auto remaining = object.value("remaining").toDouble(-1);
    if (remaining >= 0 && limit > 0)
        return 100.0 - remaining * 100.0 / limit;
    return -1;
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
    notificationsDir = stateHome() + "/omarchy/notifications";
    agentLocalStatusPath = stateHome() + "/omarchy/agent-local/status.json";
    usageDir = stateHome() + "/omarchy/agents/usage";
    startedAt = QDateTime::currentMSecsSinceEpoch() / 1000.0;

    inhibitorTimer.setInterval(4000);
    connect(&inhibitorTimer, &QTimer::timeout, this, &GuiBridge::pollInhibitors);
    scanTimer.setInterval(4000);
    connect(&scanTimer, &QTimer::timeout, this, &GuiBridge::scanNotifications);
    connect(&scanTimer, &QTimer::timeout, this, &GuiBridge::scanWorkflows);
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
    connect(&workflowWatcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &) {
        scanWorkflows();
    });
    connect(&workflowWatcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &path) {
        if (QFileInfo(path).isDir())
            addWorkflowPaths();
        scanWorkflows();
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
    addWorkflowPaths();
    pollInhibitors();
    scanNotifications();
    scanWorkflows();
    inhibitorTimer.start();
    scanTimer.start();
}

void GuiBridge::addWorkflowPaths()
{
    if (QFileInfo::exists(agentLocalStatusPath) && !workflowWatcher.files().contains(agentLocalStatusPath))
        workflowWatcher.addPath(agentLocalStatusPath);
    if (QFileInfo(usageDir).isDir() && !workflowWatcher.directories().contains(usageDir))
        workflowWatcher.addPath(usageDir);
    if (!QFileInfo::exists(agentLocalStatusPath)) {
        const auto parent = QFileInfo(agentLocalStatusPath).absolutePath();
        if (QFileInfo(parent).isDir() && !workflowWatcher.directories().contains(parent))
            workflowWatcher.addPath(parent);
    }
    for (const auto &entry : QDir(usageDir).entryInfoList({QStringLiteral("*.json")}, QDir::Files))
        if (!workflowWatcher.files().contains(entry.absoluteFilePath()))
            workflowWatcher.addPath(entry.absoluteFilePath());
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
        const auto category = entry.value("category").toString();
        const bool reminder = app.contains("reminder", Qt::CaseInsensitive)
            || category.contains("reminder", Qt::CaseInsensitive)
            || summary.contains("reminder", Qt::CaseInsensitive)
            || body.contains("reminder", Qt::CaseInsensitive);
        if (reminder) {
            if (QSettings().value("workflows/reactToReminders", false).toBool()) {
                auto text = summary;
                if (!body.isEmpty() && body != summary)
                    text += QStringLiteral(" · ") + body;
                store->cue(QStringLiteral("Reminder"), text, QStringLiteral("#f59e0b"));
            }
            continue;
        }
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

void GuiBridge::scanWorkflows()
{
    updateDictation();
    const auto baseline = firstWorkflowScan;
    if (QSettings().value("workflows/watchLocalModels", true).toBool())
        scanLocalModels(baseline);
    if (QSettings().value("workflows/watchAgentQuotas", true).toBool())
        scanAgentQuotas(baseline);
    firstWorkflowScan = false;
}

void GuiBridge::scanLocalModels(bool baseline)
{
    QFile file(agentLocalStatusPath);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const auto root = QJsonDocument::fromJson(file.read(512 * 1024)).object();
    const auto models = root.value("models").toObject();
    QSet<QString> present;
    for (auto it = models.begin(); it != models.end(); ++it) {
        const auto name = it.key();
        const auto modelKey = slug(name);
        present.insert(modelKey);
        const auto state = modelState(it.value());
        const auto previous = modelStates.value(modelKey);
        modelStates[modelKey] = state;
        if (baseline || previous == state)
            continue;
        if (readyState(state) && !readyState(previous)) {
            QJsonObject event;
            event["session"] = "model:" + modelKey;
            event["activity"] = "ready";
            event["agent"] = "local-model";
            event["label"] = "Local model";
            event["project"] = name;
            event["kind"] = "model";
            event["detail"] = QStringLiteral("Local model ready · %1").arg(name);
            store->accept(event);
        } else if (failedState(state)) {
            QJsonObject event;
            event["session"] = "model:" + modelKey;
            event["activity"] = "blocked";
            event["agent"] = "local-model";
            event["label"] = "Local model";
            event["project"] = name;
            event["kind"] = "model";
            event["detail"] = QStringLiteral("Local model needs attention · %1").arg(name);
            store->accept(event);
        }
    }
    for (auto it = modelStates.begin(); it != modelStates.end();) {
        if (!present.contains(it.key()) && !it.value().isEmpty())
            it = modelStates.erase(it);
        else
            ++it;
    }

    const auto shareError = root.value("share_error").toString();
    if (!baseline && !shareError.isEmpty() && shareError != lastShareError) {
        QJsonObject event;
        event["session"] = "model:share";
        event["activity"] = "blocked";
        event["agent"] = "local-model";
        event["label"] = "Local model";
        event["project"] = "Sharing";
        event["kind"] = "model";
        event["detail"] = shareError.left(140);
        store->accept(event);
    }
    lastShareError = shareError;
}

void GuiBridge::scanAgentQuotas(bool baseline)
{
    QDir directory(usageDir);
    const auto threshold = qBound(1, QSettings().value("workflows/quotaThreshold", 90).toInt(), 100);
    for (const auto &entry : directory.entryInfoList({QStringLiteral("*.json")}, QDir::Files)) {
        QFile file(entry.absoluteFilePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const auto root = QJsonDocument::fromJson(file.read(512 * 1024)).object();
        auto percent = percentValue(root);
        const auto windows = root.value("windows").toArray();
        for (const auto &window : windows)
            percent = qMax(percent, percentValue(window));
        const bool nearLimit = root.value("exhausted").toBool()
            || root.value("rateLimited").toBool()
            || root.value("rate_limited").toBool()
            || percent >= threshold;
        const auto id = entry.completeBaseName();
        const auto key = slug(id);
        if (!nearLimit) {
            if (quotaNear.remove(key)) {
                QJsonObject cleared;
                cleared["session"] = "quota:" + key;
                cleared["activity"] = "clear";
                store->accept(cleared);
                quotaNotifiedAt.remove(key);
            }
            continue;
        }
        if (baseline || !quotaNear.contains(key))
            quotaNotifiedAt.remove(key);
        quotaNear.insert(key);
        if (baseline)
            continue;
        const auto now = QDateTime::currentMSecsSinceEpoch();
        if (quotaNotifiedAt.value(key) > 0 && now - quotaNotifiedAt.value(key) < 30 * 60 * 1000)
            continue;
        quotaNotifiedAt[key] = now;
        auto label = labelFor(id);
        if (label == id)
            label = id.left(1).toUpper() + id.mid(1);
        QJsonObject event;
        event["session"] = "quota:" + key;
        event["activity"] = "waiting";
        event["agent"] = key;
        event["label"] = label;
        event["project"] = "Account";
        event["kind"] = "system";
        event["action"] = "omarchy-agents";
        event["detail"] = QStringLiteral("%1 account near limit").arg(label);
        store->accept(event);
    }
}

void GuiBridge::updateDictation()
{
    if (!QSettings().value("workflows/showDictationCue", false).toBool())
        return;
    bool listening = false;
    for (const auto &name : {QStringLiteral("superwhisper"), QStringLiteral("voxtype"),
                             QStringLiteral("hex"), QStringLiteral("whisperflow")}) {
        QProcess probe;
        probe.start(QStringLiteral("pgrep"), {QStringLiteral("-x"), name});
        if (probe.waitForFinished(180) && probe.exitCode() == 0) {
            listening = true;
            break;
        }
    }
    store->setListening(listening);
}
