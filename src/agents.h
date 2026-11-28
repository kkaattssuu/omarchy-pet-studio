#pragma once

#include <QStringList>
#include <QVariantList>

struct GenerationAgent {
    QString id;
    QString label;
    QString executable;
    QStringList arguments;

    QStringList commandArguments(const QString &prompt, const QString &workspace) const;
};

QList<GenerationAgent> generationAgents();
QVariantList generationAgentOptions(const QList<GenerationAgent> &agents);
