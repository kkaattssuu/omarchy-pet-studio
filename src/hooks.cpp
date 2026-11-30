#include "hooks.h"

#include "agents.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QTextStream>
#include <unistd.h>

namespace {
QString configHome()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
}

QString appExecutable()
{
    return QCoreApplication::applicationFilePath();
}

QString shellQuote(QString value)
{
    value.replace("'", "'\\''");
    return "'" + value + "'";
}

QString stamp()
{
    return QDateTime::currentDateTimeUtc().toString("yyyyMMddTHHmmsszzz");
}

bool readJson(const QString &path, QJsonObject *object, QString *error)
{
    QFile file(path);
    if (!file.exists())
        return true;
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("Could not read %1").arg(path);
        return false;
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.read(2 * 1024 * 1024), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error)
            *error = QStringLiteral("%1 is not valid JSON; leaving it unchanged").arg(path);
        return false;
    }
    *object = document.object();
    return true;
}

bool writeJson(const QString &path, const QJsonObject &object, QString *error)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    if (QFile::exists(path)) {
        const auto backup = path + ".before-pet-studio-" + stamp() + ".bak";
        if (!QFile::copy(path, backup)) {
            if (error)
                *error = QStringLiteral("Could not back up %1").arg(path);
            return false;
        }
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QStringLiteral("Could not write %1").arg(path);
        return false;
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error)
            *error = QStringLiteral("Could not save %1").arg(path);
        return false;
    }
    return true;
}

bool commandForAgent(const QString &command, const QString &agent)
{
    return command.contains("omarchy-pet-studio") && command.contains("hook " + agent);
}

bool groupHasOurHook(const QJsonArray &groups, const QString &agent)
{
    for (const auto &group : groups) {
        for (const auto &handler : group.toObject().value("hooks").toArray())
            if (commandForAgent(handler.toObject().value("command").toString(), agent))
                return true;
    }
    return false;
}

QJsonObject handlerFor(const QString &agent)
{
    return {{"type", "command"}, {"command", Hooks::hookCommand(agent)}, {"timeout", 5}};
}

QString codexPath()
{
    return qEnvironmentVariable("CODEX_HOME", QDir::homePath() + "/.codex") + "/hooks.json";
}

QString claudePath()
{
    return qEnvironmentVariable("CLAUDE_CONFIG_DIR", QDir::homePath() + "/.claude")
        + "/settings.json";
}

QString openCodePluginDir()
{
    auto root = qEnvironmentVariable("OPENCODE_CONFIG_DIR");
    if (root.isEmpty())
        root = configHome() + "/opencode";
    return root + "/plugins/omarchy-pet-studio-activity";
}

QString settingsHookPath(const QString &agent)
{
    if (agent == "codex")
        return codexPath();
    if (agent == "claude")
        return claudePath();
    return {};
}

QStringList eventsFor(const QString &agent)
{
    if (agent == "codex")
        return {"UserPromptSubmit", "PermissionRequest", "PostToolUse", "Stop",
                "Interrupt", "SessionEnd"};
    if (agent == "claude")
        return {"UserPromptSubmit", "PreToolUse", "PostToolUse", "Notification",
                "Stop", "SubagentStop", "SessionEnd"};
    return {};
}
}

QVariantMap HookAgentStatus::toVariant() const
{
    return {{"id", id}, {"label", label}, {"detected", detected}, {"installed", installed},
            {"installable", installable}, {"detail", detail},
            {"status", installed ? QStringLiteral("Connected")
                     : detected ? QStringLiteral("Not connected")
                                : QStringLiteral("Not installed")}};
}

QString Hooks::normalizeAgent(const QString &id)
{
    const auto clean = id.trimmed().toLower();
    static const QHash<QString, QString> aliases{
        {"open-code", "opencode"}, {"claude-code", "claude"}, {"cursor", "cursor-agent"},
        {"antigravity", "agy"}, {"antigravity-cli", "agy"}, {"gemini", "agy"},
        {"gemini-cli", "agy"}, {"github-copilot", "copilot"}, {"omp", "pi"},
        {"oh-my-pi", "pi"}, {"local", "pi"},
    };
    return aliases.value(clean, clean);
}

QString Hooks::agentLabel(const QString &id)
{
    static const QHash<QString, QString> labels{
        {"codex", "Codex"}, {"opencode", "OpenCode"}, {"claude", "Claude Code"},
        {"cursor-agent", "Cursor Agent"}, {"agy", "Antigravity"}, {"pi", "Pi"},
        {"amp", "Amp"}, {"copilot", "GitHub Copilot"}, {"crush", "Crush"},
        {"devin", "Devin"}, {"grok", "Grok"}, {"kilo", "Kilo Code"},
        {"kimi", "Kimi Code"}, {"qwen", "Qwen Code"}, {"hermes", "Hermes"},
        {"t3", "T3 Code"}, {"t3-code", "T3 Code"}, {"orca", "Orca"},
    };
    return labels.value(id, id.isEmpty() ? QStringLiteral("Agent") : id);
}

QString Hooks::omarchyDefaultAgent()
{
    QFile file(configHome() + "/omarchy/defaults/agent");
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const auto value = QString::fromUtf8(file.read(256)).trimmed();
    return value.isEmpty() ? QString() : normalizeAgent(value);
}

bool Hooks::supportsHooks(const QString &id)
{
    const auto agent = normalizeAgent(id);
    return agent == "codex" || agent == "opencode" || agent == "claude"
        || agent == "cursor-agent" || agent == "agy";
}

QList<HookAgentStatus> Hooks::statuses()
{
    QSet<QString> detected;
    QHash<QString, QString> labels;
    for (const auto &agent : generationAgents()) {
        detected.insert(agent.id);
        labels.insert(agent.id, agent.label);
    }

    const QStringList order{"codex", "opencode", "claude", "cursor-agent", "agy"};
    QList<HookAgentStatus> result;
    for (const auto &id : order) {
        HookAgentStatus status;
        status.id = id;
        status.label = labels.value(id, agentLabel(id));
        status.detected = detected.contains(id);
        status.installable = id == "codex" || id == "opencode" || id == "claude";
        if (id == "opencode") {
            status.installed = QFileInfo::exists(openCodePluginDir() + "/server.js");
        } else if (status.installable) {
            QJsonObject root;
            QString error;
            if (readJson(settingsHookPath(id), &root, &error))
                status.installed = groupHasOurHook(root.value("hooks").toObject().value("UserPromptSubmit").toArray(), id);
        }
        if (status.installed)
            status.detail = QStringLiteral("Hooks connected");
        else if (status.installable && status.detected)
            status.detail = QStringLiteral("Detected — connect to receive activity");
        else if (status.detected)
            status.detail = QStringLiteral("Detected — reports through desktop notifications");
        else
            status.detail = QStringLiteral("Not installed");
        result.append(status);
    }
    return result;
}

QString Hooks::hookCommand(const QString &agent)
{
    return shellQuote(appExecutable()) + " hook " + normalizeAgent(agent);
}

bool Hooks::install(const QString &inputAgent, QString *error)
{
    const auto agent = normalizeAgent(inputAgent);
    if (agent == "opencode") {
        const QDir destination(openCodePluginDir());
        if (!QDir().mkpath(destination.absolutePath())) {
            if (error)
                *error = QStringLiteral("Could not create %1").arg(destination.absolutePath());
            return false;
        }
        for (const auto &name : {QStringLiteral("server.js"), QStringLiteral("package.json")}) {
            QFile resource(":/integrations/opencode/" + name);
            if (!resource.open(QIODevice::ReadOnly)) {
                if (error)
                    *error = QStringLiteral("The bundled OpenCode plugin is missing.");
                return false;
            }
            QSaveFile file(destination.filePath(name));
            if (!file.open(QIODevice::WriteOnly)
                || file.write(resource.readAll()) < 0 || !file.commit()) {
                if (error)
                    *error = QStringLiteral("Could not install the OpenCode plugin.");
                return false;
            }
        }
        return true;
    }

    if (agent != "codex" && agent != "claude") {
        if (error)
            *error = QStringLiteral("%1 does not have a one-click hook installer yet.").arg(agentLabel(agent));
        return false;
    }

    const auto path = settingsHookPath(agent);
    QJsonObject root;
    if (!readJson(path, &root, error))
        return false;
    auto hooks = root.value("hooks").toObject();
    const auto command = hookCommand(agent);
    for (const auto &event : eventsFor(agent)) {
        auto groups = hooks.value(event).toArray();
        bool found = false;
        for (const auto &group : groups)
            if (groupHasOurHook(QJsonArray{group}, agent))
                found = true;
        if (!found) {
            QJsonObject handler = handlerFor(agent);
            handler["command"] = command;
            groups.append(QJsonObject{{"hooks", QJsonArray{handler}}});
        }
        hooks[event] = groups;
    }
    root["hooks"] = hooks;
    return writeJson(path, root, error);
}

bool Hooks::uninstall(const QString &inputAgent, QString *error)
{
    const auto agent = normalizeAgent(inputAgent);
    if (agent == "opencode") {
        QDir directory(openCodePluginDir());
        if (!directory.exists())
            return true;
        if (!directory.removeRecursively()) {
            if (error)
                *error = QStringLiteral("Could not remove %1").arg(directory.absolutePath());
            return false;
        }
        return true;
    }
    if (agent != "codex" && agent != "claude") {
        if (error)
            *error = QStringLiteral("%1 has no managed hooks.").arg(agentLabel(agent));
        return false;
    }
    const auto path = settingsHookPath(agent);
    QJsonObject root;
    if (!readJson(path, &root, error))
        return false;
    auto hooks = root.value("hooks").toObject();
    for (const auto &event : eventsFor(agent)) {
        QJsonArray kept;
        for (const auto &groupValue : hooks.value(event).toArray()) {
            auto group = groupValue.toObject();
            QJsonArray handlers;
            for (const auto &handlerValue : group.value("hooks").toArray()) {
                const auto handler = handlerValue.toObject();
                if (!commandForAgent(handler.value("command").toString(), agent))
                    handlers.append(handler);
            }
            if (!handlers.isEmpty()) {
                group["hooks"] = handlers;
                kept.append(group);
            }
        }
        if (kept.isEmpty())
            hooks.remove(event);
        else
            hooks[event] = kept;
    }
    if (hooks.isEmpty())
        root.remove("hooks");
    else
        root["hooks"] = hooks;
    return writeJson(path, root, error);
}

QJsonObject Hooks::parseHookPayload(const QString &inputAgent, const QJsonObject &payload)
{
    const auto agent = normalizeAgent(inputAgent);
    auto session = payload.value("session_id").toString();
    if (session.isEmpty())
        session = payload.value("sessionId").toString();
    if (session.isEmpty())
        session = payload.value("conversation_id").toString();
    if (session.isEmpty())
        session = payload.value("thread_id").toString();
    if (session.isEmpty())
        session = QString::number(::getppid());
    session = session.left(200);

    auto hook = payload.value("hook_event_name").toString();
    if (hook.isEmpty())
        hook = payload.value("event").toString();
    if (hook.isEmpty())
        hook = payload.value("hook").toString();
    const auto normalized = hook.toLower();

    QString activity;
    if (normalized.contains("promptsubmit") || normalized.contains("beforesubmitprompt")
        || normalized == "sessionstart" || normalized == "precompact"
        || normalized == "pretooluse")
        activity = "working";
    else if (normalized == "posttooluse" || normalized == "afterfileedit"
             || normalized == "aftershellexecution")
        activity = "resume";
    else if (normalized.contains("permission") || normalized == "notification"
             || normalized == "beforeshellexecution")
        activity = "waiting";
    else if (normalized == "stop" || normalized == "afteragentresponse")
        activity = "complete";
    else if (normalized == "subagentstop")
        activity = {};
    else if (normalized == "interrupt" || normalized == "sessionend")
        activity = "clear";
    else if (normalized.contains("error") || normalized.contains("fail"))
        activity = "failed";

    if (normalized == "stop" && agent == "codex"
        && payload.value("last_assistant_message").toString().isEmpty())
        activity = "clear";
    if (activity.isEmpty())
        return {};

    auto project = payload.value("cwd").toString();
    if (project.isEmpty())
        project = payload.value("workspace").toString();
    if (project.isEmpty())
        project = QDir::currentPath();
    project = QFileInfo(project).fileName();
    if (project.isEmpty())
        project = QStringLiteral("workspace");

    auto detail = payload.value("message").toString();
    if (detail.isEmpty() && activity == "complete")
        detail = QStringLiteral("Turn finished");
    if (detail.isEmpty() && activity == "blocked")
        detail = payload.value("error").toString();

    qint64 pid = static_cast<qint64>(payload.value("pid").toDouble());
    if (pid <= 0)
        pid = ::getppid();

    return {
        {"session", agent + ":" + session},
        {"activity", activity},
        {"agent", agent},
        {"label", agentLabel(agent)},
        {"project", project.left(80)},
        {"detail", detail.left(140)},
        {"turn", payload.value("turn_id").toString().left(256)},
        {"pid", static_cast<double>(pid)},
    };
}
