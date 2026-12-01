#pragma once

#include <QJsonObject>
#include <QList>
#include <QPointF>
#include <QString>

struct HyprWindow {
    QString address;
    QString title;
    QString className;
    QString initialClass;
    QString workspace;
    qint64 pid = 0;

    bool isValid() const { return !address.isEmpty(); }
};

class Hyprland {
public:
    static bool available();
    static QPointF cursorPosition(QPointF fallback = {});
    static QJsonObject activeWindow();
    static QString activeAddress();
    static QString activeWorkspace();
    static QList<HyprWindow> clients();
    static bool focusWindow(const QString &address);
    static HyprWindow resolveWindow(qint64 pid);
    static HyprWindow findByClass(const QString &needle);
};
