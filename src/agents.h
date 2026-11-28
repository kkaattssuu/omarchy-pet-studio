#pragma once

#include <QHash>
#include <QStringList>
#include <QVariantList>

struct GenerationAgent {
    QString id;
    QString label;
    QString executable;
    QStringList arguments;
    QStringList referenceArguments;
    QStringList modelArguments;

    bool supportsModel() const { return !modelArguments.isEmpty(); }
    QStringList commandArguments(const QString &prompt, const QString &workspace,
                                 const QString &referenceImage = {},
                                 const QString &model = {}) const;
};

QList<GenerationAgent> generationAgents();
QVariantList generationAgentOptions(const QList<GenerationAgent> &agents,
                                    const QHash<QString, QString> &savedModels = {});
QString sanitizeModelName(const QString &model);
QStringList cachedAgentModels(const GenerationAgent &agent);
QStringList modelListCommand(const GenerationAgent &agent);
QStringList parseModelListOutput(const QString &agentId, const QString &output);
