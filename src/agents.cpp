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
    QStringList referenceArguments;
    QStringList modelArguments;
};

QList<AgentDefinition> definitions()
{
    const QStringList modelFlag{"--model", "{model}"};
    return {
        {"codex", "Codex", {"codex"}, "codex",
         {"exec", "--skip-git-repo-check", "--sandbox", "workspace-write", "{prompt}"},
         {"exec", "--image", "{reference}", "--skip-git-repo-check", "--sandbox", "workspace-write", "{prompt}"},
         modelFlag},
        {"opencode", "OpenCode", {"opencode"}, "opencode",
         {"run", "--auto", "--archived", "--", "{prompt}"},
         {"run", "--auto", "--archived", "--file", "{reference}", "--", "{prompt}"},
         modelFlag},
        {"claude", "Claude Code", {"claude"}, "claude",
         {"--print", "--permission-mode", "acceptEdits", "--allowedTools", "Read,Write,Edit,Bash", "{prompt}"},
         {}, modelFlag},
        {"agy", "Antigravity CLI", {"agy"}, "antigravity-cli",
         {"--print", "--mode", "auto", "{prompt}"}, {}, modelFlag},
        {"amp", "Amp", {"amp"}, "amp", {"--execute", "{prompt}"}, {}, {}},
        {"copilot", "GitHub Copilot", {"copilot"}, "copilot",
         {"--allow-tool=write({workspace}/**)", "--prompt", "{prompt}"}, {}, {}},
        {"crush", "Crush", {"crush"}, "crush", {"run", "--quiet", "{prompt}"}, {}, modelFlag},
        {"cursor-agent", "Cursor Agent", {"cursor-agent", "agent"}, "cursor-agent",
         {"--print", "--trust", "{prompt}"}, {}, modelFlag},
        {"devin", "Devin", {"devin"}, "http-devin",
         {"--permission-mode", "accept-edits", "--print", "{prompt}"}, {}, modelFlag},
        {"gemini", "Gemini CLI", {"gemini"}, "gemini",
         {"--approval-mode", "auto_edit", "--prompt", "{prompt}"}, {}, modelFlag},
        {"grok", "Grok", {"grok"}, "grok",
         {"--permission-mode", "acceptEdits", "--single", "{prompt}"}, {}, modelFlag},
        {"kilo", "Kilo Code", {"kilo", "kilocode"}, "npm-kilocode-cli",
         {"run", "--auto", "--", "{prompt}"},
         {"run", "--auto", "--file", "{reference}", "--", "{prompt}"},
         modelFlag},
        {"kimi", "Kimi Code", {"kimi"}, "npm-moonshot-ai-kimi-code",
         {"--yolo", "--prompt", "{prompt}"}, {}, modelFlag},
        {"pi", "Pi", {"pi"}, "pi",
         {"--print", "{prompt}"},
         {"--print", "@{reference}", "{prompt}"},
         modelFlag},
        {"qwen", "Qwen Code", {"qwen"}, "qwen",
         {"--approval-mode", "auto-edit", "--prompt", "{prompt}"}, {}, modelFlag},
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
        QStringList referenceArguments;
        bool validReferenceArgs = true;
        if (config.contains("referenceArgs")) {
            if (!config.value("referenceArgs").isArray()) {
                validReferenceArgs = false;
            } else {
                const auto refValues = config.value("referenceArgs").toArray();
                for (const auto &argument : refValues)
                    if (argument.isString())
                        referenceArguments.append(argument.toString());
                validReferenceArgs = referenceArguments.size() == refValues.size()
                                     && referenceArguments.contains("{prompt}");
            }
        }
        QStringList modelArguments;
        bool validModelArgs = true;
        if (config.contains("modelArgs")) {
            if (!config.value("modelArgs").isArray()) {
                validModelArgs = false;
            } else {
                const auto modelValues = config.value("modelArgs").toArray();
                for (const auto &argument : modelValues)
                    if (argument.isString())
                        modelArguments.append(argument.toString());
                validModelArgs = modelArguments.size() == modelValues.size()
                                 && std::any_of(modelArguments.cbegin(), modelArguments.cend(),
                                                [](const QString &arg) { return arg.contains("{model}"); });
            }
        }
        if (validReferenceArgs && validModelArgs && arguments.size() == values.size() && arguments.contains("{prompt}"))
            agents.append({id, label.left(80), {command}, {}, arguments, referenceArguments, modelArguments});
    }
    return agents;
}

void appendUnique(QStringList &list, const QString &value)
{
    const auto cleaned = sanitizeModelName(value);
    if (!cleaned.isEmpty() && !list.contains(cleaned))
        list.append(cleaned);
}
}

QString sanitizeModelName(const QString &model)
{
    QString cleaned = model.trimmed().left(160);
    if (cleaned.isEmpty() || cleaned.startsWith('-') || cleaned.contains('\n')
        || cleaned.contains('\r') || cleaned.contains(QChar::Null)) {
        return {};
    }
    return cleaned;
}

QStringList GenerationAgent::commandArguments(const QString &prompt, const QString &workspace,
                                              const QString &referenceImage,
                                              const QString &model) const
{
    const auto &templateArgs = (!referenceImage.isEmpty() && !referenceArguments.isEmpty())
        ? referenceArguments
        : arguments;
    const auto cleanModel = sanitizeModelName(model);
    QStringList expandedModel;
    if (!cleanModel.isEmpty() && !modelArguments.isEmpty()) {
        expandedModel.reserve(modelArguments.size());
        for (auto arg : modelArguments) {
            arg.replace("{model}", cleanModel);
            expandedModel.append(arg);
        }
    }

    const bool hasLeadingSubcommand = !templateArgs.isEmpty()
        && !templateArgs.first().startsWith('-')
        && templateArgs.first() != "{prompt}";
    const int modelInsertIndex = hasLeadingSubcommand ? 1 : 0;

    QStringList result;
    result.reserve(templateArgs.size() + expandedModel.size());
    for (int i = 0; i < templateArgs.size(); ++i) {
        if (i == modelInsertIndex && !expandedModel.isEmpty())
            result.append(expandedModel);
        auto argument = templateArgs[i];
        if (argument == "{prompt}") {
            result.append(prompt);
        } else {
            argument.replace("{workspace}", workspace);
            if (!referenceImage.isEmpty())
                argument.replace("{reference}", referenceImage);
            result.append(argument);
        }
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
            agents.append({definition.id, definition.label, executable,
                           definition.arguments, definition.referenceArguments,
                           definition.modelArguments});
    }
    return agents;
}

QVariantList generationAgentOptions(const QList<GenerationAgent> &agents,
                                    const QHash<QString, QString> &savedModels)
{
    QVariantList result;
    for (const auto &agent : agents) {
        result.append(QVariantMap{
            {"id", agent.id},
            {"label", agent.label},
            {"executable", agent.executable},
            {"supportsModel", agent.supportsModel()},
            {"model", sanitizeModelName(savedModels.value(agent.id))},
        });
    }
    return result;
}

QStringList cachedAgentModels(const GenerationAgent &agent)
{
    QStringList models;
    if (agent.id == "codex") {
        const QDir codexHome(qEnvironmentVariable("CODEX_HOME", QDir::homePath() + "/.codex"));
        QFile file(codexHome.filePath("models_cache.json"));
        if (file.open(QIODevice::ReadOnly)) {
            const auto doc = QJsonDocument::fromJson(file.read(2 * 1024 * 1024)).object();
            for (const auto &entry : doc.value("models").toArray()) {
                const auto obj = entry.toObject();
                const auto slug = obj.value("slug").toString();
                if (slug == "codex-auto-review" || slug == "gpt-reserve")
                    continue;
                appendUnique(models, slug);
            }
        }
    } else if (agent.id == "opencode") {
        const auto stateHome = qEnvironmentVariable("XDG_STATE_HOME", QDir::homePath() + "/.local/state");
        QFile file(QDir(stateHome).filePath("opencode/model.json"));
        if (file.open(QIODevice::ReadOnly)) {
            const auto doc = QJsonDocument::fromJson(file.read(256 * 1024)).object();
            for (const auto &group : {"favorite", "recent"}) {
                for (const auto &entry : doc.value(group).toArray()) {
                    const auto obj = entry.toObject();
                    const auto provider = obj.value("providerID").toString();
                    const auto modelId = obj.value("modelID").toString();
                    if (!provider.isEmpty() && !modelId.isEmpty())
                        appendUnique(models, provider + "/" + modelId);
                }
            }
        }
    }
    return models;
}

QStringList modelListCommand(const GenerationAgent &agent)
{
    if (agent.id == "opencode")
        return {"models"};
    if (agent.id == "cursor-agent")
        return {"--list-models"};
    if (agent.id == "devin")
        return {"models"};
    return {};
}

QStringList parseModelListOutput(const QString &agentId, const QString &output)
{
    static const QRegularExpression ansi(QStringLiteral("\\x1b\\[[0-?]*[ -/]*[@-~]"));
    static const QRegularExpression openCodeModel(QStringLiteral("^[A-Za-z0-9._-]+/[A-Za-z0-9._:/#-]+$"));
    static const QRegularExpression tokenPattern(QStringLiteral("^([A-Za-z0-9._:/#-]+)(?:\\s|$)"));
    QString clean = output;
    clean.remove(ansi);
    clean.replace('\r', '\n');

    QStringList models;
    for (const auto &rawLine : clean.split('\n', Qt::SkipEmptyParts)) {
        const auto line = rawLine.trimmed();
        if (line.isEmpty() || line.startsWith('#') || line.startsWith("Warning:"))
            continue;
        if (agentId == "opencode") {
            if (openCodeModel.match(line).hasMatch())
                appendUnique(models, line);
        } else {
            const auto match = tokenPattern.match(line);
            if (match.hasMatch()) {
                const auto candidate = match.captured(1);
                if (candidate.size() >= 3 && !candidate.endsWith(':'))
                    appendUnique(models, candidate);
            }
        }
    }
    return models;
}
