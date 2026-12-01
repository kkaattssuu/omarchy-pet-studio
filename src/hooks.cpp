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

namespace {
constexpr auto kShellBlockStart = "# >>> omarchy-pet-studio >>>";
constexpr auto kShellBlockEnd = "# <<< omarchy-pet-studio <<<";

QString dataHome()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
}

QString bashrcPath()
{
    return qEnvironmentVariable("HOME", QDir::homePath()) + "/.bashrc";
}

QString shellScript()
{
    return QStringLiteral(R"BASH(# Omarchy Pet Studio long-command tracking (managed file).
# Sourced from ~/.bashrc by `omarchy-pet-studio hooks install shell`.
__pet_studio_enabled() {
  case $- in *i*) ;; *) return 1 ;; esac
  command -v omarchy-pet-studio >/dev/null 2>&1
}
__pet_studio_ignore() {
  case "${1##*/}" in
    nvim|vim|vi|nano|emacs|less|more|man|btop|htop|top|tmux|herdr|ssh|mosh|claude|codex|opencode|agy|pi|omarchy-pet-studio|pet-studio|watch|tail) return 0 ;;
  esac
  case "$1" in
    *omarchy-pet-studio*) return 0 ;;
  esac
  return 1
}
__pet_studio_debug() {
  [ -n "${COMP_LINE:-}" ] && return
  case "$BASH_COMMAND" in
    __pet_studio_*|PROMPT_COMMAND*) return ;;
  esac
  __pet_studio_start="${EPOCHREALTIME:-}"
  __pet_studio_cmd="$BASH_COMMAND"
}
__pet_studio_prompt() {
  local status=$?
  local start="${__pet_studio_start:-}"
  local cmd="${__pet_studio_cmd:-}"
  __pet_studio_start=""
  __pet_studio_cmd=""
  [ -n "$start" ] && [ -n "$cmd" ] || return 0
  local now="${EPOCHREALTIME:-}"
  [ -n "$now" ] || return 0
  local ms=$(( (${now/./} - ${start/./}) / 1000 ))
  local min="${PET_STUDIO_MIN_SECONDS:-15}"
  (( ms >= min * 1000 )) || return 0
  __pet_studio_ignore "$cmd" && return 0
  ( omarchy-pet-studio report --label "$cmd" --duration-ms "$ms" --exit "$status" \
      --pid "$$" --project "${PWD##*/}" >/dev/null 2>&1 & )
}
if __pet_studio_enabled; then
  case ";${PROMPT_COMMAND:-};" in
    *";__pet_studio_prompt;"*) ;;
    *) PROMPT_COMMAND="__pet_studio_prompt${PROMPT_COMMAND:+;$PROMPT_COMMAND}" ;;
  esac
  trap '__pet_studio_debug' DEBUG
fi
)BASH");
}

QString omarchyEventScript(const QString &event)
{
    const auto app = shellQuote(appExecutable());
    if (event == "post-update")
        return QStringLiteral("#!/bin/sh\n# Managed by Omarchy Pet Studio\nexec %1 activity system:omarchy-update ready "
                              "\"System update finished\"\n").arg(app);
    if (event == "battery-low")
        return QStringLiteral("#!/bin/sh\n# Managed by Omarchy Pet Studio\nexec %1 activity system:battery waiting "
                              "\"Battery at ${1:-low}%\"\n").arg(app);
    if (event == "theme-set")
        return QStringLiteral("#!/bin/sh\n# Managed by Omarchy Pet Studio\nexec %1 omarchy-event theme-set \"$@\"\n")
            .arg(app);
    return {};
}
}

QString Hooks::shellIntegrationPath()
{
    return dataHome() + "/omarchy-pet-studio/shell/pet-studio.bash";
}

bool Hooks::shellIntegrationInstalled()
{
    QFile file(bashrcPath());
    if (!file.open(QIODevice::ReadOnly))
        return false;
    return QString::fromUtf8(file.readAll()).contains(kShellBlockStart);
}

bool Hooks::installShellIntegration(QString *error)
{
    const auto scriptPath = shellIntegrationPath();
    if (!QDir().mkpath(QFileInfo(scriptPath).absolutePath())) {
        if (error)
            *error = QStringLiteral("Could not create %1").arg(QFileInfo(scriptPath).absolutePath());
        return false;
    }
    QSaveFile script(scriptPath);
    if (!script.open(QIODevice::WriteOnly) || script.write(shellScript().toUtf8()) < 0 || !script.commit()) {
        if (error)
            *error = QStringLiteral("Could not write %1").arg(scriptPath);
        return false;
    }

    const auto rcPath = bashrcPath();
    QString content;
    QFile rc(rcPath);
    if (rc.exists()) {
        if (!rc.open(QIODevice::ReadOnly)) {
            if (error)
                *error = QStringLiteral("Could not read %1").arg(rcPath);
            return false;
        }
        content = QString::fromUtf8(rc.readAll());
        if (!QFile::copy(rcPath, rcPath + ".before-pet-studio-" + stamp() + ".bak")) {
            if (error)
                *error = QStringLiteral("Could not back up %1").arg(rcPath);
            return false;
        }
    }
    const auto start = content.indexOf(kShellBlockStart);
    if (start >= 0) {
        const auto end = content.indexOf(kShellBlockEnd, start);
        if (end >= 0)
            content.remove(start, end + int(qstrlen(kShellBlockEnd)) - start);
    }
    if (!content.isEmpty() && !content.endsWith('\n'))
        content += '\n';
    content += QStringLiteral("%1\n[ -f %2 ] && . %2\n%3\n")
                   .arg(QString::fromLatin1(kShellBlockStart), shellQuote(scriptPath),
                        QString::fromLatin1(kShellBlockEnd));
    QSaveFile file(rcPath);
    if (!file.open(QIODevice::WriteOnly) || file.write(content.toUtf8()) < 0 || !file.commit()) {
        if (error)
            *error = QStringLiteral("Could not write %1").arg(rcPath);
        return false;
    }
    return true;
}

bool Hooks::uninstallShellIntegration(QString *error)
{
    const auto rcPath = bashrcPath();
    QFile rc(rcPath);
    if (!rc.exists())
        return true;
    if (!rc.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("Could not read %1").arg(rcPath);
        return false;
    }
    auto content = QString::fromUtf8(rc.readAll());
    const auto start = content.indexOf(kShellBlockStart);
    if (start >= 0) {
        const auto end = content.indexOf(kShellBlockEnd, start);
        if (end >= 0)
            content.remove(start, end + int(qstrlen(kShellBlockEnd)) - start);
        if (!QFile::copy(rcPath, rcPath + ".before-pet-studio-" + stamp() + ".bak")) {
            if (error)
                *error = QStringLiteral("Could not back up %1").arg(rcPath);
            return false;
        }
        QSaveFile file(rcPath);
        if (!file.open(QIODevice::WriteOnly) || file.write(content.toUtf8()) < 0 || !file.commit()) {
            if (error)
                *error = QStringLiteral("Could not write %1").arg(rcPath);
            return false;
        }
    }
    QFile::remove(shellIntegrationPath());
    return true;
}

QStringList Hooks::omarchyHookEvents()
{
    return {QStringLiteral("post-update"), QStringLiteral("battery-low"), QStringLiteral("theme-set")};
}

QString Hooks::omarchyHookPath(const QString &event)
{
    return configHome() + "/omarchy/hooks/" + event + ".d/50-omarchy-pet-studio.sh";
}

bool Hooks::omarchyHookInstalled(const QString &event)
{
    return QFileInfo::exists(omarchyHookPath(event));
}

bool Hooks::installOmarchyHook(const QString &event, QString *error)
{
    const auto script = omarchyEventScript(event);
    if (script.isEmpty()) {
        if (error)
            *error = QStringLiteral("%1 is not a supported Omarchy hook.").arg(event);
        return false;
    }
    const auto path = omarchyHookPath(event);
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
        if (error)
            *error = QStringLiteral("Could not create %1").arg(QFileInfo(path).absolutePath());
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(script.toUtf8()) < 0 || !file.commit()) {
        if (error)
            *error = QStringLiteral("Could not write %1").arg(path);
        return false;
    }
    QFile::setPermissions(path, QFile::permissions(path) | QFileDevice::ExeOwner
                                    | QFileDevice::ExeGroup | QFileDevice::ExeOther);
    return true;
}

bool Hooks::uninstallOmarchyHook(const QString &event, QString *error)
{
    const auto path = omarchyHookPath(event);
    if (!QFile::exists(path))
        return true;
    if (!QFile::remove(path)) {
        if (error)
            *error = QStringLiteral("Could not remove %1").arg(path);
        return false;
    }
    return true;
}
