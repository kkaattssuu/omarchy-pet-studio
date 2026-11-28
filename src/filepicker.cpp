#include "filepicker.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QUuid>

namespace {
constexpr auto service = "org.freedesktop.portal.Desktop";
constexpr auto desktop = "/org/freedesktop/portal/desktop";
constexpr auto chooserInterface = "org.freedesktop.portal.FileChooser";
constexpr auto requestInterface = "org.freedesktop.portal.Request";
constexpr auto responseSignal = "Response";
}

FilePicker::~FilePicker()
{
    if (busy()) {
        disconnectResponse();
        auto close = QDBusMessage::createMethodCall(service, requestPath, requestInterface, "Close");
        QDBusConnection::sessionBus().call(close, QDBus::NoBlock);
    }
}

void FilePicker::open(bool directory, const QString &title, const QString &acceptLabel)
{
    if (busy())
        return;

    const auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        emit failed(tr("The desktop file chooser is unavailable."));
        return;
    }

    auto sender = bus.baseService().mid(1);
    sender.replace('.', '_');
    const auto token = QStringLiteral("pet_") + QUuid::createUuid().toString(QUuid::Id128);
    // Watch the predictable path before sending OpenFile so a fast response is not lost.
    const auto predicted = QStringLiteral("%1/request/%2/%3").arg(desktop, sender, token);
    if (!watch(predicted)) {
        emit failed(tr("Could not listen for the desktop file chooser."));
        return;
    }

    emit busyChanged();
    const QString dialogTitle = title.isEmpty()
        ? (directory ? tr("Choose a pet bundle folder") : tr("Choose a pet file"))
        : title;
    const QString buttonLabel = acceptLabel.isEmpty() ? tr("Import") : acceptLabel;
    const QVariantMap options{{"handle_token", token}, {"directory", directory},
                              {"multiple", false}, {"modal", true},
                              {"accept_label", buttonLabel}};
    auto call = QDBusMessage::createMethodCall(service, desktop, chooserInterface, "OpenFile");
    call << QString() << dialogTitle << options;
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(call, 10000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, predicted](QDBusPendingCallWatcher *pending) {
        const QDBusPendingReply<QDBusObjectPath> reply = *pending;
        pending->deleteLater();
        if (requestPath != predicted)
            return;
        if (reply.isError()) {
            finish();
            emit failed(tr("Could not open the desktop file chooser. %1").arg(reply.error().message()));
        } else if (reply.value().path() != requestPath) {
            disconnectResponse();
            if (!watch(reply.value().path())) {
                finish();
                emit failed(tr("Could not listen for the desktop file chooser."));
            }
        }
    });
}

bool FilePicker::watch(const QString &path)
{
    if (path.isEmpty() || !QDBusConnection::sessionBus().connect(service, path, requestInterface, responseSignal,
                                                               this, SLOT(response(uint,QVariantMap))))
        return false;
    requestPath = path;
    return true;
}

void FilePicker::disconnectResponse()
{
    QDBusConnection::sessionBus().disconnect(service, requestPath, requestInterface, responseSignal,
                                             this, SLOT(response(uint,QVariantMap)));
}

void FilePicker::finish()
{
    disconnectResponse();
    requestPath.clear();
    emit busyChanged();
}

void FilePicker::response(uint result, const QVariantMap &data)
{
    finish();
    if (result == 1)
        return;
    if (result != 0) {
        emit failed(tr("The desktop file chooser could not return a selection."));
        return;
    }

    const auto selection = data.value("uris").toStringList();
    const auto url = QUrl(selection.value(0));
    if (!url.isLocalFile() || url.toLocalFile().isEmpty()) {
        emit failed(tr("Choose a local pet file or bundle folder."));
        return;
    }
    emit chosen(url);
}
