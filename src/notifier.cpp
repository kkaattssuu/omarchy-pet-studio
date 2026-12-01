#include "notifier.h"

#include "activity.h"
#include "hyprland.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QVariantMap>

namespace {
constexpr const char *kService = "org.freedesktop.Notifications";
constexpr const char *kPath = "/org/freedesktop/Notifications";
constexpr const char *kInterface = "org.freedesktop.Notifications";

bool systemDndActive()
{
    if (!QSettings().value("notifications/respectSystemDnd", true).toBool())
        return false;
    const auto state = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    QFile file(QDir(state.isEmpty() ? QDir::homePath() + "/.local/state" : state)
                   .filePath("omarchy/notifications/quiet.json"));
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const auto object = QJsonDocument::fromJson(file.read(64 * 1024)).object();
    return object.value("dnd").toBool() || object.value("enabled").toBool();
}

QString soundPath(const QString &kind)
{
    const auto directory = QStringLiteral("/usr/share/sounds/freedesktop/stereo/");
    const auto name = kind == "waiting" ? QStringLiteral("message-new-instant.oga")
                    : kind == "blocked" ? QStringLiteral("dialog-error.oga")
                                        : QStringLiteral("complete.oga");
    const auto path = directory + name;
    return QFile::exists(path) ? path : QString();
}
}

DesktopNotifier::DesktopNotifier(ActivityStore *store, QObject *parent)
    : QObject(parent), store(store)
{
    auto bus = QDBusConnection::sessionBus();
    busReady = bus.isConnected();
    if (!busReady)
        return;

    bus.connect(kService, kPath, kInterface, "ActionInvoked", this,
                SLOT(actionInvoked(uint,QString)));
    bus.connect(kService, kPath, kInterface, "NotificationClosed", this,
                SLOT(notificationClosed(uint,uint)));

    if (store) {
        connect(store, &ActivityStore::notify, this,
                [this](const QVariantMap &session, const QString &kind) {
                    notifySession(session, kind);
                });
        connect(store, &ActivityStore::changed, this, &DesktopNotifier::syncVisibility);
    }
}

bool DesktopNotifier::available() const
{
    return busReady;
}

bool DesktopNotifier::shouldSuppress(const QVariantMap &session, const QString &kind) const
{
    if (!busReady || !store || store->muted())
        return true;
    if (systemDndActive())
        return true;
    QSettings settings;
    const int mode = settings.value("notifications/mode", 0).toInt();
    if (mode == 2)
        return true;
    if (kind == "waiting" && !settings.value("notifications/notifyWaiting", true).toBool())
        return true;
    if (kind == "ready" && !settings.value("notifications/notifyReady", true).toBool())
        return true;
    if (kind == "blocked" && !settings.value("notifications/notifyBlocked", true).toBool())
        return true;
    if (kind == "unknown" && !settings.value("notifications/notifyUnknown", true).toBool())
        return true;
    if (session.value("external").toBool())
        return true;

    if (mode == 0) {
        auto window = session.value("window").toString();
        const auto pid = static_cast<qint64>(session.value("pid").toDouble());
        if (window.isEmpty() && pid > 0)
            window = Hyprland::resolveWindow(pid).address;
        const auto active = Hyprland::activeAddress();
        if (!window.isEmpty() && !active.isEmpty() && window == active)
            return true;
    }
    return false;
}

void DesktopNotifier::notifySession(const QVariantMap &session, const QString &kind)
{
    if (shouldSuppress(session, kind))
        return;
    const auto id = session.value("id").toString();
    if (id.isEmpty())
        return;

    auto label = session.value("label").toString();
    if (label.isEmpty())
        label = session.value("agent").toString();
    auto status = session.value("status").toString();
    if (status.isEmpty()) {
        status = kind == "waiting" ? tr("Needs input")
               : kind == "blocked" ? tr("Blocked")
               : kind == "unknown" ? tr("Unknown")
                                   : tr("Ready");
    }
    const auto title = QStringLiteral("%1 · %2").arg(label, status);
    QVariantMap hints{
        {"desktop-entry", "omarchy-pet-studio"},
        {"category", "im.received"},
        {"urgency", 0},
        {"sender-pid", static_cast<int>(QCoreApplication::applicationPid())},
    };

    QDBusInterface interface(QString::fromLatin1(kService), QString::fromLatin1(kPath),
                             QString::fromLatin1(kInterface), QDBusConnection::sessionBus());
    if (!interface.isValid())
        return;
    const uint replaces = notifications.value(id, 0);
    const auto message = interface.call(QStringLiteral("Notify"),
                                        QStringLiteral("Pet Studio"), replaces,
                                        QStringLiteral("omarchy-pet-studio"),
                                        title, QString(),
                                        QStringList{QStringLiteral("default"), QStringLiteral("Open")},
                                        hints, toastDurationMs);
    if (message.type() != QDBusMessage::ReplyMessage || message.arguments().isEmpty())
        return;
    const uint notification = message.arguments().first().toUInt();
    if (notification == 0)
        return;
    if (replaces != notification)
        sessionsByNotification.remove(replaces);
    notifications.insert(id, notification);
    sessionsByNotification.insert(notification, id);
    if (QSettings().value("notifications/sound", false).toBool())
        playSound(kind);
}

void DesktopNotifier::syncVisibility()
{
    if (!store)
        return;
    const auto ids = notifications.keys();
    for (const auto &id : ids) {
        const auto session = store->session(id);
        if (session.id.isEmpty() || !session.unread || session.state == "running")
            closeForSession(id);
    }
}

void DesktopNotifier::closeForSession(const QString &sessionId)
{
    const uint notification = notifications.take(sessionId);
    if (notification == 0)
        return;
    sessionsByNotification.remove(notification);
    QDBusInterface interface(QString::fromLatin1(kService), QString::fromLatin1(kPath),
                             QString::fromLatin1(kInterface), QDBusConnection::sessionBus());
    if (interface.isValid())
        interface.call(QStringLiteral("CloseNotification"), notification);
}

void DesktopNotifier::closeAll()
{
    const auto ids = notifications.keys();
    for (const auto &id : ids)
        closeForSession(id);
}

void DesktopNotifier::playSound(const QString &kind)
{
    const auto path = soundPath(kind);
    if (path.isEmpty())
        return;
    QProcess::startDetached(QStringLiteral("pw-play"), {path});
}

void DesktopNotifier::actionInvoked(uint notification, const QString &action)
{
    Q_UNUSED(action)
    const auto sessionId = sessionsByNotification.value(notification);
    if (sessionId.isEmpty())
        return;
    closeForSession(sessionId);
    if (store)
        store->markRead(sessionId);
    emit focusRequested(sessionId);
}

void DesktopNotifier::notificationClosed(uint notification, uint reason)
{
    Q_UNUSED(reason)
    const auto sessionId = sessionsByNotification.take(notification);
    if (sessionId.isEmpty())
        return;
    notifications.remove(sessionId);
}
