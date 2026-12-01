import QtQuick
import Quickshell
import Quickshell.Io
import qs.Commons as Commons
import qs.Ui as Ui

Ui.Panel {
    id: root
    moduleName: "io.github.vuhungthang.pet-studio"
    manageIpc: false

    property Item anchorItem: null
    property Item hostWidget: null
    property string errorText: ""

    readonly property var activity: (root.hostWidget && root.hostWidget.activity)
                                    ? root.hostWidget.activity : ({})
    readonly property var sessions: (activity.sessions || []).slice(0, 5)
    readonly property int unreadCount: Number(activity.unreadCount || 0)
    readonly property bool muted: activity.muted === true
    readonly property bool systemDnd: activity.dnd === true
    readonly property bool hasReadSessions: (activity.sessions || []).some(function(s) {
        return !s.unread && (s.state === "ready" || s.state === "blocked" || s.state === "unknown")
    })
    readonly property string topState: sessions.length > 0 ? String(sessions[0].state || "idle") : "idle"

    function open() {
        errorText = ""
        root.hostWidget?.refresh()
        controller.show()
    }

    function switchPanel(direction) {
        return root.bar?.switchPanelFrom(root.hostWidget, direction) ?? false
    }

    function run(args) {
        if (action.running)
            return
        errorText = ""
        action.command = command(args)
        action.running = true
    }

    function stateColor(state) {
        if (state === "waiting") return "#f59e0b"
        if (state === "blocked") return "#ef4444"
        if (state === "ready") return "#22c55e"
        if (state === "unknown") return "#94a3b8"
        if (state === "review" || state === "running") return root.bar ? root.bar.urgent : "#ffd60a"
        return root.barForeground
    }

    function tint(hex, alpha) {
        const c = Qt.color(hex || "#7e8d83")
        return Qt.rgba(c.r, c.g, c.b, alpha)
    }

    Commons.Translations {
        id: strings
        directory: Qt.resolvedUrl("i18n")
    }

    Process {
        id: action
        stderr: StdioCollector { id: errors }
        onExited: function(exitCode, exitStatus) {
            if (exitCode !== 0 || exitStatus !== 0)
                root.errorText = errors.text.trim().slice(0, 260) || strings.t("error")
            root.hostWidget?.refresh()
        }
    }

    Ui.KeyboardPanel {
        id: panel
        anchorItem: root.anchorItem
        owner: root.hostWidget ?? root
        bar: root.bar
        open: root.opened
        focusTarget: keyCatcher
        contentWidth: panel.fittedContentWidth(Commons.Style.space(300))
        contentHeight: panel.fittedContentHeight(rows.implicitHeight)

        Ui.PanelKeyCatcher {
            id: keyCatcher
            anchors.fill: parent
            onCloseRequested: root.close()
            onTabRequested: function(direction) { root.switchPanel(direction) }

            Column {
                id: rows
                width: parent.width
                spacing: Commons.Style.space(6)

                Item {
                    width: parent.width
                    height: headerRow.implicitHeight

                    Row {
                        id: headerRow
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 6

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: strings.t("activity")
                            color: root.barForeground
                            font.family: Commons.Style.font.family
                            font.pixelSize: Commons.Style.font.subtitle
                            font.bold: true
                        }

                        Rectangle {
                            visible: root.unreadCount > 0
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.max(18, badgeText.implicitWidth + 10)
                            height: 18
                            radius: 9
                            color: root.tint(root.stateColor(root.topState), 0.18)

                            Text {
                                id: badgeText
                                anchors.centerIn: parent
                                text: root.unreadCount
                                color: root.stateColor(root.topState)
                                font.family: Commons.Style.font.family
                                font.pixelSize: Commons.Style.font.caption
                                font.bold: true
                            }
                        }
                    }

                    Rectangle {
                        visible: root.hasReadSessions
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: clearBtnText.implicitWidth + 10
                        height: 20
                        radius: 5
                        color: clearBtnArea.containsMouse ? Qt.rgba(1, 1, 1, 0.08) : "transparent"

                        Text {
                            id: clearBtnText
                            anchors.centerIn: parent
                            textFormat: Text.PlainText
                            text: strings.t("clearRead")
                            color: root.barForeground
                            opacity: clearBtnArea.containsMouse ? 0.95 : 0.6
                            font.family: Commons.Style.font.family
                            font.pixelSize: Commons.Style.font.caption
                        }
                        MouseArea {
                            id: clearBtnArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.run(["clear-read"])
                        }
                    }
                }

                Column {
                    width: parent.width
                    spacing: 3
                    visible: root.sessions.length > 0

                    Repeater {
                        model: root.sessions

                        delegate: Rectangle {
                            id: row
                            required property var modelData
                            readonly property string colorHex: root.stateColor(modelData.state)
                            readonly property bool isUnread: modelData.unread === true
                            readonly property bool hovered: rowArea.containsMouse || dismissArea.containsMouse
                            width: parent.width
                            height: 46
                            radius: 8
                            color: hovered ? Qt.rgba(1, 1, 1, 0.08)
                                 : isUnread ? Qt.rgba(1, 1, 1, 0.035) : "transparent"

                            Rectangle {
                                visible: row.isUnread
                                width: 3
                                radius: 2
                                anchors.left: parent.left
                                anchors.leftMargin: 3
                                anchors.top: parent.top
                                anchors.topMargin: 8
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: 8
                                color: row.colorHex
                            }

                            MouseArea {
                                id: rowArea
                                anchors.fill: parent
                                anchors.rightMargin: 28
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.run(["focus", row.modelData.id])
                                    root.close()
                                }
                            }

                            Item {
                                anchors.left: parent.left
                                anchors.leftMargin: row.isUnread ? 11 : 8
                                anchors.right: dismiss.left
                                anchors.rightMargin: 4
                                anchors.verticalCenter: parent.verticalCenter
                                height: 34

                                Item {
                                    id: panelTopLine
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    height: 17

                                    Row {
                                        id: panelRightMeta
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        spacing: 5

                                        Text {
                                            visible: (row.modelData.workspace || "").length > 0
                                            anchors.verticalCenter: parent.verticalCenter
                                            textFormat: Text.PlainText
                                            text: "WS " + (row.modelData.workspace || "")
                                            color: root.barForeground
                                            opacity: 0.55
                                            font.family: Commons.Style.font.family
                                            font.pixelSize: Commons.Style.font.caption
                                        }

                                        Text {
                                            id: panelAge
                                            anchors.verticalCenter: parent.verticalCenter
                                            textFormat: Text.PlainText
                                            text: row.modelData.age || ""
                                            color: root.barForeground
                                            opacity: 0.45
                                            font.family: Commons.Style.font.family
                                            font.pixelSize: Commons.Style.font.caption
                                        }
                                    }

                                    Row {
                                        anchors.left: parent.left
                                        anchors.right: panelRightMeta.left
                                        anchors.rightMargin: 6
                                        anchors.verticalCenter: parent.verticalCenter
                                        spacing: 6

                                        Rectangle {
                                            width: 7
                                            height: 7
                                            radius: 4
                                            anchors.verticalCenter: parent.verticalCenter
                                            color: row.colorHex
                                        }

                                        Text {
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: parent.width - 13
                                            textFormat: Text.PlainText
                                            text: row.modelData.label
                                            color: root.barForeground
                                            font.family: Commons.Style.font.family
                                            font.pixelSize: Commons.Style.font.body
                                            font.bold: true
                                            elide: Text.ElideRight
                                        }
                                    }
                                }

                                Row {
                                    anchors.left: parent.left
                                    anchors.leftMargin: 13
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    spacing: 5

                                    Text {
                                        id: panelStatus
                                        textFormat: Text.PlainText
                                        text: row.modelData.status
                                        color: row.colorHex
                                        font.family: Commons.Style.font.family
                                        font.pixelSize: Commons.Style.font.caption
                                        font.bold: true
                                    }

                                    Text {
                                        visible: (row.modelData.project || row.modelData.detail || row.modelData.branch || "").length > 0
                                        width: Math.max(0, parent.width - panelStatus.implicitWidth - 5)
                                        textFormat: Text.PlainText
                                        text: {
                                            const label = (row.modelData.label || "").trim().toLowerCase()
                                            let base = (row.modelData.project || "").trim()
                                            if (!base)
                                                base = (row.modelData.detail || "").trim()
                                            if (label && base.toLowerCase().startsWith(label))
                                                base = base.slice(label.length).replace(/^(\s*·\s*|\s+)/, "")
                                            let text = base.length > 0 ? "· " + base : ""
                                            if ((row.modelData.branch || "").length > 0)
                                                text += " · " + row.modelData.branch
                                            if ((row.modelData.url || "").length > 0)
                                                text += " ↗"
                                            return text
                                        }
                                        color: root.barForeground
                                        opacity: 0.65
                                        font.family: Commons.Style.font.family
                                        font.pixelSize: Commons.Style.font.caption
                                        elide: Text.ElideRight
                                    }
                                }
                            }

                            Rectangle {
                                id: dismiss
                                width: 20
                                height: 20
                                radius: 6
                                anchors.right: parent.right
                                anchors.rightMargin: 4
                                anchors.verticalCenter: parent.verticalCenter
                                color: dismissArea.containsMouse ? Qt.rgba(1, 1, 1, 0.12) : "transparent"

                                Text {
                                    anchors.centerIn: parent
                                    text: "✕"
                                    color: root.barForeground
                                    opacity: dismissArea.containsMouse ? 0.95 : (row.hovered ? 0.65 : 0.35)
                                    font.pixelSize: 10
                                }
                                MouseArea {
                                    id: dismissArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.run(["dismiss", row.modelData.id])
                                }
                            }
                        }
                    }
                }

                Text {
                    width: parent.width
                    visible: root.sessions.length === 0
                    textFormat: Text.PlainText
                    text: strings.t("noActivity")
                    color: root.barForeground
                    opacity: 0.6
                    font.family: Commons.Style.font.family
                    font.pixelSize: Commons.Style.font.body
                    wrapMode: Text.Wrap
                }

                Text {
                    width: parent.width
                    visible: root.systemDnd
                    textFormat: Text.PlainText
                    text: strings.t("dndOn")
                    color: root.barForeground
                    opacity: 0.55
                    font.family: Commons.Style.font.family
                    font.pixelSize: Commons.Style.font.caption
                    wrapMode: Text.Wrap
                }

                Ui.Button {
                    visible: root.sessions.length > 0 || root.muted
                    width: parent.width
                    focusable: true
                    leftAlign: true
                    text: root.muted ? strings.t("unmute") : strings.t("mute")
                    onClicked: root.run(["mute", "toggle"])
                }

                Rectangle {
                    width: parent.width
                    height: 1
                    color: root.barForeground
                    opacity: 0.12
                }

                Ui.Button {
                    width: parent.width
                    focusable: true
                    leftAlign: true
                    text: strings.t("toggle")
                    onClicked: root.run(["toggle"])
                }

                Ui.Button {
                    width: parent.width
                    focusable: true
                    leftAlign: true
                    text: strings.t("studio")
                    onClicked: root.launchStudio(false)
                }

                Ui.Button {
                    width: parent.width
                    focusable: true
                    leftAlign: true
                    text: strings.t("preferences")
                    onClicked: root.launchStudio(true)
                }

                Text {
                    width: parent.width
                    visible: text.length > 0
                    textFormat: Text.PlainText
                    text: root.errorText
                    color: root.barForeground
                    font.family: Commons.Style.font.family
                    font.pixelSize: Commons.Style.font.body
                    wrapMode: Text.Wrap
                }
            }
        }
    }

    function launchStudio(preferences) {
        const args = preferences ? ["open", "--preferences"] : ["open"]
        Quickshell.execDetached(command(args))
        close()
    }

    function command(args) {
        return ["/bin/sh", "-c",
            'if [ -x "$HOME/.local/bin/omarchy-pet-studio" ]; then exec "$HOME/.local/bin/omarchy-pet-studio" "$@"; fi; exec omarchy-pet-studio "$@"',
            "pet-studio"].concat(args)
    }
}
