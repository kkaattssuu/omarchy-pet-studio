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

    function open() {
        errorText = ""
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
        if (state === "review" || state === "running") return root.bar ? root.bar.urgent : "#ffd60a"
        return root.barForeground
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
        }
    }

    Ui.KeyboardPanel {
        id: panel
        anchorItem: root.anchorItem
        owner: root.hostWidget ?? root
        bar: root.bar
        open: root.opened
        focusTarget: keyCatcher
        contentWidth: panel.fittedContentWidth(Commons.Style.space(270))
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

                Row {
                    width: parent.width
                    spacing: 6

                    Text {
                        textFormat: Text.PlainText
                        text: strings.t("activity")
                        color: root.barForeground
                        font.family: Commons.Style.font.family
                        font.pixelSize: Commons.Style.font.subtitle
                        font.bold: true
                    }

                    Rectangle {
                        visible: root.unreadCount > 0
                        width: badgeText.implicitWidth + 12
                        height: 18
                        radius: 9
                        color: Qt.rgba(0.96, 0.62, 0.04, 0.18)
                        Text {
                            id: badgeText
                            anchors.centerIn: parent
                            text: root.unreadCount
                            color: "#f59e0b"
                            font.family: Commons.Style.font.family
                            font.pixelSize: Commons.Style.font.caption
                            font.bold: true
                        }
                    }

                }

                Column {
                    width: parent.width
                    spacing: 2
                    visible: root.sessions.length > 0

                    Repeater {
                        model: root.sessions

                        delegate: Rectangle {
                            id: row
                            required property var modelData
                            width: parent.width
                            height: 40
                            radius: 7
                            color: rowArea.containsMouse ? Qt.rgba(1, 1, 1, 0.06) : "transparent"

                            Rectangle {
                                id: dot
                                width: 8
                                height: 8
                                radius: 4
                                anchors.left: parent.left
                                anchors.leftMargin: 6
                                anchors.verticalCenter: parent.verticalCenter
                                color: root.stateColor(row.modelData.state)
                            }

                            Column {
                                anchors.left: dot.right
                                anchors.leftMargin: 8
                                anchors.right: dismiss.left
                                anchors.rightMargin: 4
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 1

                                Text {
                                    width: parent.width
                                    textFormat: Text.PlainText
                                    text: row.modelData.label
                                    color: root.barForeground
                                    font.family: Commons.Style.font.family
                                    font.pixelSize: Commons.Style.font.body
                                    font.bold: true
                                    elide: Text.ElideRight
                                }

                                Text {
                                    width: parent.width
                                    textFormat: Text.PlainText
                                    text: {
                                        const s = row.modelData
                                        let value = s.status
                                        if (s.project)
                                            value += " · " + s.project
                                        return value
                                    }
                                    color: root.barForeground
                                    opacity: 0.65
                                    font.family: Commons.Style.font.family
                                    font.pixelSize: Commons.Style.font.caption
                                    elide: Text.ElideRight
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
                                color: dismissArea.containsMouse ? Qt.rgba(1, 1, 1, 0.1) : "transparent"
                                Text {
                                    anchors.centerIn: parent
                                    text: "✕"
                                    color: root.barForeground
                                    opacity: 0.6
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

                            MouseArea {
                                id: rowArea
                                anchors.fill: parent
                                anchors.rightMargin: 28
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.run(["focus", row.modelData.id])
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

                Row {
                    width: parent.width
                    spacing: 6
                    visible: root.sessions.length > 0

                    Ui.Button {
                        width: (parent.width - parent.spacing) / 2
                        focusable: true
                        text: root.muted ? strings.t("unmute") : strings.t("mute")
                        onClicked: root.run(["mute", "toggle"])
                    }

                    Ui.Button {
                        width: (parent.width - parent.spacing) / 2
                        focusable: true
                        text: strings.t("clearRead")
                        onClicked: root.run(["clear-read"])
                    }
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
