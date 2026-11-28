#include "agents.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <algorithm>

namespace {
struct AgentDefinition {
    QString id;
    QString label;
    QStringList commands;
    QString misePackage;
    QStringList arguments;
};

QList<AgentDefinition> definitions()
{
    return {
        {"codex", "Codex", {"codex"}, "codex",
         {"exec", "--skip-git-repo-check", "--sandbox", "workspace-write", "{prompt}"}},
        {"opencode", "OpenCode", {"opencode"}, "opencode", {"run", "--", "{prompt}"}},
        {"claude", "Claude Code", {"claude"}, "claude",
         {"--print", "--permission-mode", "acceptEdits", "{prompt}"}},
        {"agy", "Antigravity CLI", {"agy"}, "antigravity-cli", {"--print", "{prompt}"}},
        {"amp", "Amp", {"amp"}, "amp", {"--execute", "{prompt}"}},
        {"copilot", "GitHub Copilot", {"copilot"}, "copilot",
         {"--allow-tool=write({workspace}/**)", "--prompt", "{prompt}"}},
        {"crush", "Crush", {"crush"}, "crush", {"run", "--quiet", "{prompt}"}},
        {"cursor-agent", "Cursor Agent", {"cursor-agent", "agent"}, "cursor-agent",
         {"--print", "--trust", "{prompt}"}},
        {"devin", "Devin", {"devin"}, "http-devin",
         {"--permission-mode", "accept-edits", "--print", "{prompt}"}},
        {"gemini", "Gemini CLI", {"gemini"}, "gemini",
         {"--approval-mode", "auto_edit", "--prompt", "{prompt}"}},
        {"grok", "Grok", {"grok"}, "grok",
         {"--permission-mode", "acceptEdits", "--single", "{prompt}"}},
        {"kilo", "Kilo Code", {"kilo", "kilocode"}, "npm-kilocode-cli", {"run", "{prompt}"}},
        {"kimi", "Kimi Code", {"kimi"}, "npm-moonshot-ai-kimi-code", {"--prompt", "{prompt}"}},
        {"pi", "Pi", {"pi"}, "pi", {"--print", "{prompt}"}},
        {"qwen", "Qwen Code", {"qwen"}, "qwen",
         {"--approval-mode", "auto-edit", "--prompt", "{prompt}"}},
    };
}

QStringList executablePaths(const QString &miseRoot)
{
    auto paths = qEnvironmentVariable("PATH").split(QDir::listSeparator(), Qt::SkipEmptyParts);
    const auto home = QDir::homePath();
    paths.append({home + "/.local/bin", home + "/.cargo/bin", home + "/.bun/bin",
                  home + "/.npm-global/bin", home + "/.local/share/pnpm"});
    paths.removeIf([&miseRoot](const QString &path) {
        const auto clean = QDir::cleanPath(path);
        // A mise shim can exist for a tool that has never been installed.
        return !QDir::isAbsolutePath(clean) || clean == miseRoot + "/shims" || clean.endsWith("/mise/shims");
    });
    paths.removeDuplicates();
    return paths;
}

QString findInDirectory(const QDir &base, const QStringList &commands)
{
    for (const auto &subdir : {QString(), QStringLiteral("bin"), QStringLiteral(".mise-bins"),
                               QStringLiteral("node_modules/.bin")}) {
        const QDir directory(base.filePath(subdir));
        for (const auto &command : commands) {
            const auto path = QStandardPaths::findExecutable(command, {directory.absolutePath()});
            if (!path.isEmpty())
                return path;
        }
    }
    return {};
}

QString findAgent(const AgentDefinition &definition, const QStringList &paths, const QString &miseRoot)
{
    for (const auto &command : definition.commands) {
        if (QDir::isAbsolutePath(command))
            return QStandardPaths::findExecutable(command);
        if (command.contains('/'))
            continue;
        const auto path = QStandardPaths::findExecutable(command, paths);
        if (path.isEmpty())
            continue;
        // The generic Cursor alias can also be an unrelated program.
        if (definition.id != "cursor-agent" || command != "agent" ||
            QFileInfo(path).canonicalFilePath().contains("cursor", Qt::CaseInsensitive))
            return path;
    }

    if (definition.misePackage.isEmpty())
        return {};
    const QDir installs(miseRoot + "/installs/" + definition.misePackage);
    auto versions = installs.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Time);
    if (versions.removeOne("latest"))
        versions.prepend("latest");
    for (const auto &version : versions) {
        const QDir directory(installs.filePath(version));
        if (const auto path = findInDirectory(directory, definition.commands); !path.isEmpty())
            return path;
        // Some releases unpack into one extra directory named after the binary or archive.
        for (const auto &command : definition.commands) {
            const auto children = directory.entryList({command, command + "_*"},
                                                       QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
            for (const auto &child : children) {
                const auto path = findInDirectory(QDir(directory.filePath(child)), definition.commands);
                if (!path.isEmpty())
                    return path;
            }
        }
    }
    return {};
}

QList<AgentDefinition> customDefinitions()
{
    QFile file(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/omarchy-pet-studio/agents.json");
    if (!file.open(QIODevice::ReadOnly))
        return {};
    constexpr qint64 maxConfigBytes = 64 * 1024;
    const auto bytes = file.read(maxConfigBytes + 1);
    if (bytes.size() > maxConfigBytes)
        return {};
    const auto entries = QJsonDocument::fromJson(bytes).array();
    static const QRegularExpression validId(QStringLiteral("^[a-z0-9][a-z0-9-]{0,39}$"));

    QList<AgentDefinition> agents;
    for (const auto &entry : entries) {
        const auto config = entry.toObject();
        const auto id = config.value("id").toString();
        const auto label = config.value("label").toString();
        const auto command = config.value("command").toString();
        if (!validId.match(id).hasMatch() || label.isEmpty() || command.isEmpty())
            continue;
        QStringList arguments;
        const auto values = config.value("args").toArray();
        for (const auto &argument : values)
            if (argument.isString())
                arguments.append(argument.toString());
        if (arguments.size() == values.size() && arguments.contains("{prompt}"))
            agents.append({id, label.left(80), {command}, {}, arguments});
    }
    return agents;
}
}

QStringList GenerationAgent::commandArguments(const QString &prompt, const QString &workspace) const
{
    QStringList result;
    result.reserve(arguments.size());
    for (auto argument : arguments) {
        if (argument == "{prompt}")
            result.append(prompt);
        else
            result.append(argument.replace("{workspace}", workspace));
    }
    return result;
}

QList<GenerationAgent> generationAgents()
{
    const auto miseRoot = QDir::cleanPath(qEnvironmentVariable(
        "MISE_DATA_DIR", QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/mise"));
    const auto paths = executablePaths(miseRoot);
    auto candidates = definitions();
    const auto custom = customDefinitions();
    for (const auto &definition : custom) {
        const auto duplicate = std::any_of(candidates.cbegin(), candidates.cend(),
                                           [&definition](const AgentDefinition &existing) {
                                               return existing.id == definition.id;
                                           });
        if (!duplicate)
            candidates.append(definition);
    }

    QList<GenerationAgent> agents;
    for (const auto &definition : candidates) {
        const auto executable = findAgent(definition, paths, miseRoot);
        if (!executable.isEmpty())
            agents.append({definition.id, definition.label, executable, definition.arguments});
    }
    return agents;
}

QVariantList generationAgentOptions(const QList<GenerationAgent> &agents)
{
    QVariantList result;
    for (const auto &agent : agents)
        result.append(QVariantMap{{"id", agent.id}, {"label", agent.label}, {"executable", agent.executable}});
    return result;
}
