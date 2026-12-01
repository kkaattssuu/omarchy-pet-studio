#pragma once

#include <QByteArray>
#include <QLocalSocket>
#include <QObject>
#include <QString>

// Event-driven reader for Hyprland's .socket2.sock. The daemon and the overlay
// use it instead of polling so focus, fullscreen and capture changes arrive
// immediately.
class HyprlandWatcher : public QObject {
    Q_OBJECT
public:
    explicit HyprlandWatcher(QObject *parent = nullptr);

    bool start();
    bool active() const { return connected; }

    static QString socketPath();

signals:
    void activeWindowChanged(const QString &address, const QString &className);
    void fullscreenChanged(bool fullscreen);
    void selectionLayerChanged(bool open);
    void focusedMonitorChanged(const QString &monitor);

private:
    void readLines();
    void handleLine(const QByteArray &line);

    QLocalSocket socket;
    QByteArray buffer;
    QString address;
    QString className;
    bool connected = false;
    bool fullscreen = false;
    bool selection = false;
};
