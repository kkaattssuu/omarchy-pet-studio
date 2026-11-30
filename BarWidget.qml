pragma ComponentBehavior: Bound
import QtQuick
import Quickshell
import Quickshell.Io
import qs.Commons as Commons
import qs.Ui as Ui
import "." as Local

Ui.BarWidget {
    id: root
    moduleName: "io.github.vuhungthang.pet-studio"

    readonly property Local.Panel details: panelLoader.item as Local.Panel
    readonly property bool opened: details?.opened ?? false
    readonly property bool popoutSwitchClosing: details?.popoutSwitchClosing ?? false

    property var activity: ({})
    readonly property int unreadCount: Number(activity.unreadCount || 0)
    readonly property string aggregate: String(activity.aggregate || "idle")
    readonly property bool active: unreadCount > 0 || aggregate === "running" || aggregate === "review"
    readonly property color statusColor: aggregate === "waiting" ? "#f59e0b"
                                       : aggregate === "blocked" ? "#ef4444"
                                       : aggregate === "ready" ? "#22c55e"
                                       : (root.bar ? root.bar.urgent : "#ffd60a")
    readonly property color badgeTextColor: aggregate === "blocked" ? "#ffffff" : "#111713"

    function open() { details?.open() }
    function close() { details?.close() }
    function toggle() { details?.toggle() }
    function closeForPopoutSwitch() { details?.closeForPopoutSwitch() }
    function refresh() {
        if (!poll.running)
            poll.running = true
    }

    implicitWidth: button.implicitWidth
    implicitHeight: button.implicitHeight

    Commons.Translations {
        id: strings
        directory: Qt.resolvedUrl("i18n")
    }

    function command(args) {
        return ["/bin/sh", "-c",
            'if [ -x "$HOME/.local/bin/omarchy-pet-studio" ]; then exec "$HOME/.local/bin/omarchy-pet-studio" "$@"; fi; exec omarchy-pet-studio "$@"',
            "pet-studio"].concat(args)
    }

    Timer {
        interval: 3000
        running: true
        repeat: true
        triggeredOnStart: true
        onTriggered: root.refresh()
    }

    Process {
        id: poll
        running: false
        command: root.command(["activity"])

        stdout: StdioCollector {
            waitForEnd: true
            onStreamFinished: {
                try {
                    const parsed = JSON.parse(text)
                    if (parsed && typeof parsed === "object")
                        root.activity = parsed
                } catch (error) {
                }
            }
        }
    }

    Loader {
        id: panelLoader
        visible: false
        sourceComponent: Local.Panel {
            bar: root.bar
            anchorItem: button
            hostWidget: root
        }
    }

    Ui.WidgetButton {
        id: button
        anchors.fill: parent
        bar: root.bar
        text: "󰏩"
        tooltipText: root.unreadCount > 0
                     ? strings.t("name") + " · " + root.unreadCount + " " + strings.t("unread")
                     : strings.t("name")
        onPressed: function(buttonCode) {
            if (buttonCode === Qt.LeftButton)
                root.toggle()
        }
    }

    Rectangle {
        visible: root.active
        width: root.unreadCount > 0 ? Math.max(14, badgeCountText.implicitWidth + 6) : 8
        height: root.unreadCount > 0 ? 14 : 8
        radius: height / 2
        anchors.right: parent.right
        anchors.rightMargin: root.unreadCount > 0 ? -3 : -1
        anchors.top: parent.top
        anchors.topMargin: root.unreadCount > 0 ? -2 : 1
        color: root.statusColor
        border.width: 1.5
        border.color: root.bar ? root.bar.background : "#111713"

        Text {
            id: badgeCountText
            anchors.centerIn: parent
            visible: root.unreadCount > 0
            text: root.unreadCount > 9 ? "9+" : String(root.unreadCount)
            color: root.badgeTextColor
            font.pixelSize: root.unreadCount > 9 ? 7 : 8
            font.bold: true
        }
    }
}
