#pragma once

#include <QImage>
#include <QJsonObject>
#include <QString>
#include <QVector>

struct Animation {
    QString name;
    int row;
    QVector<int> durations;
};

struct Pet {
    QString name;
    QImage sheet;
    QJsonObject manifest;
    QVector<Animation> animations;
    int idle = 0;
    bool looks = false;

    static Pet load(const QString &path);
    QString install() const;
    static QString remove(const QString &path);
    static QString library();
    static constexpr int cellWidth = 192;
    static constexpr int cellHeight = 208;
};
