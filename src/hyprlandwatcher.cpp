#include "hyprlandwatcher.h"

#include <QDir>
#include <QFile>
#include <QTimer>

QString HyprlandWatcher::socketPath()
{
    const auto signature = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
    if (signature.isEmpty())
        return {};
    const auto runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (!runtime.isEmpty()) {
        const auto candidate = runtime + "/hypr/" + signature + "/.socket2.sock";
        if (QFile::exists(candidate))
            return candidate;
    }
    const auto temporary = "/tmp/hypr/" + signature + "/.socket2.sock";
    if (QFile::exists(temporary))
        return temporary;
    return {};
}

HyprlandWatcher::HyprlandWatcher(QObject *parent) : QObject(parent)
{
    connect(&socket, &QLocalSocket::readyRead, this, &HyprlandWatcher::readLines);
    connect(&socket, &QLocalSocket::connected, this, [this] {
        connected = true;
    });
    connect(&socket, &QLocalSocket::disconnected, this, [this] {
        connected = false;
        // Hyprland may restart while the session lives. Retry briefly.
        QTimer::singleShot(2000, this, [this] {
            if (!connected)
                start();
        });
    });
}

bool HyprlandWatcher::start()
{
    const auto path = socketPath();
    if (path.isEmpty())
        return false;
    if (socket.state() == QLocalSocket::ConnectedState)
        return true;
    socket.connectToServer(path);
    if (!socket.waitForConnected(120))
        return false;
    connected = true;
    return true;
}

void HyprlandWatcher::readLines()
{
    buffer += socket.readAll();
    while (true) {
        const auto newline = buffer.indexOf('\n');
        if (newline < 0)
            break;
        const auto line = buffer.left(newline);
        buffer.remove(0, newline + 1);
        handleLine(line);
    }
    if (buffer.size() > 65536)
        buffer.clear();
}

void HyprlandWatcher::handleLine(const QByteArray &line)
{
    const auto separator = line.indexOf(">>");
    if (separator < 0)
        return;
    const auto event = line.left(separator);
    const auto data = QString::fromUtf8(line.mid(separator + 2));

    if (event == "activewindow") {
        const auto parts = data.split(',');
        className = parts.value(0);
        emit activeWindowChanged(address, className);
    } else if (event == "activewindowv2") {
        address = data.trimmed();
        emit activeWindowChanged(address, className);
    } else if (event == "fullscreen") {
        const bool next = data.trimmed().toInt() != 0;
        if (next != fullscreen) {
            fullscreen = next;
            emit fullscreenChanged(fullscreen);
        }
    } else if (event == "openlayer") {
        const auto layer = data.trimmed();
        if (layer.contains("selection", Qt::CaseInsensitive)
            || layer.contains("slurp", Qt::CaseInsensitive)
            || layer.contains("screenshot", Qt::CaseInsensitive)) {
            selection = true;
            emit selectionLayerChanged(true);
        }
    } else if (event == "closelayer") {
        const auto layer = data.trimmed();
        if (layer.contains("selection", Qt::CaseInsensitive)
            || layer.contains("slurp", Qt::CaseInsensitive)
            || layer.contains("screenshot", Qt::CaseInsensitive)) {
            selection = false;
            emit selectionLayerChanged(false);
        }
    } else if (event == "focusedmon") {
        emit focusedMonitorChanged(data.section(',', 0, 0).trimmed());
    }
}
