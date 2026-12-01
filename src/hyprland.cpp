#include "hyprland.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QSet>

namespace {
QString socketPath()
{
    const auto signature = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
    if (signature.isEmpty())
        return {};
    const auto runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (!runtime.isEmpty()) {
        const auto candidate = runtime + "/hypr/" + signature + "/.socket.sock";
        if (QFile::exists(candidate))
            return candidate;
    }
    const auto temporary = "/tmp/hypr/" + signature + "/.socket.sock";
    if (QFile::exists(temporary))
        return temporary;
    return {};
}

QJsonDocument request(const QByteArray &command, int timeout = 120)
{
    const auto path = socketPath();
    if (path.isEmpty())
        return {};
    QLocalSocket socket;
    socket.connectToServer(path);
    if (socket.state() != QLocalSocket::ConnectedState && !socket.waitForConnected(timeout))
        return {};
    socket.write(command);
    if (socket.bytesToWrite() && !socket.waitForBytesWritten(timeout))
        return {};
    // A dispatch reply is "ok" rather than JSON.
    if (command.startsWith("dispatch/"))
        return QJsonDocument(QJsonObject{{"ok", true}});
    if (!socket.bytesAvailable() && !socket.waitForReadyRead(timeout))
        return {};
    QByteArray data = socket.readAll();
    while (socket.bytesAvailable())
        data += socket.readAll();
    return QJsonDocument::fromJson(data);
}

QList<qint64> processAncestors(qint64 pid)
{
    QList<qint64> chain;
    QSet<qint64> seen;
    for (int depth = 0; depth < 16 && pid > 0 && !seen.contains(pid); ++depth) {
        chain.append(pid);
        seen.insert(pid);
        QFile stat("/proc/" + QString::number(pid) + "/stat");
        if (!stat.open(QIODevice::ReadOnly))
            break;
        const auto bytes = stat.read(4096);
        // The command name may contain spaces and parentheses; find the last ')'.
        const auto close = bytes.lastIndexOf(')');
        if (close < 0)
            break;
        const auto fields = bytes.mid(close + 2).split(' ');
        if (fields.size() < 2)
            break;
        pid = fields.at(1).toLongLong();
    }
    return chain;
}
}

bool Hyprland::available()
{
    return !socketPath().isEmpty();
}

QPointF Hyprland::cursorPosition(QPointF fallback)
{
    const auto document = request("j/cursorpos", 12);
    const auto cursor = document.object();
    if (!cursor.value("x").isDouble() || !cursor.value("y").isDouble())
        return fallback;
    return {cursor.value("x").toDouble(), cursor.value("y").toDouble()};
}

QJsonObject Hyprland::activeWindow()
{
    return request("j/activewindow").object();
}

QString Hyprland::activeAddress()
{
    return activeWindow().value("address").toString();
}

QString Hyprland::activeWorkspace()
{
    return request("j/activeworkspace").object().value("name").toString();
}

QList<HyprWindow> Hyprland::clients()
{
    QList<HyprWindow> result;
    for (const auto &value : request("j/clients").array()) {
        const auto object = value.toObject();
        HyprWindow window;
        window.address = object.value("address").toString();
        window.title = object.value("title").toString();
        window.className = object.value("class").toString();
        window.initialClass = object.value("initialClass").toString();
        window.workspace = object.value("workspace").toObject().value("name").toString();
        window.pid = static_cast<qint64>(object.value("pid").toDouble());
        if (!window.address.isEmpty())
            result.append(window);
    }
    return result;
}

bool Hyprland::focusWindow(const QString &address)
{
    if (address.isEmpty())
        return false;
    request("dispatch/focuswindow address:" + address.toUtf8());
    return true;
}

HyprWindow Hyprland::resolveWindow(qint64 pid)
{
    if (pid <= 0)
        return {};
    const auto chain = processAncestors(pid);
    for (const auto &window : clients()) {
        if (chain.contains(window.pid))
            return window;
    }
    return {};
}

HyprWindow Hyprland::findByClass(const QString &needle)
{
    if (needle.isEmpty())
        return {};
    for (const auto &window : clients()) {
        if (window.className.contains(needle, Qt::CaseInsensitive)
            || window.initialClass.contains(needle, Qt::CaseInsensitive)
            || window.title.contains(needle, Qt::CaseInsensitive))
            return window;
    }
    return {};
}
