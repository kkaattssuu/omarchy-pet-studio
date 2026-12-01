import QtQuick

Item {
    id: root
    focus: tray ? tray.trayOpen : false

    readonly property color panel: "#1b221e"
    readonly property color toastPanel: "#202923"
    readonly property color surface: "#232c27"
    readonly property color surfaceHover: "#2a352f"
    readonly property color line: "#333f38"
    readonly property color ink: "#edf1ec"
    readonly property color quiet: "#b1beb4"
    readonly property color muted: "#7e8d83"
    readonly property color accent: tray ? tray.accent : "#ffd60a"

    function tint(hex, alpha) {
        const c = Qt.color(hex || "#7e8d83")
        return Qt.rgba(c.r, c.g, c.b, alpha)
    }

    function displayDetail(data) {
        const d = (data.detail || "").trim()
        const p = (data.project || "").trim()
        const b = (data.branch || "").trim()
        const label = (data.label || "").trim()
        let body = d.length > 0 ? d : (p.length > 0 ? p : (data.status || ""))
        if (label.length > 0 && body.toLowerCase().startsWith(label.toLowerCase())) {
            const rest = body.slice(label.length).replace(/^(\s*·\s*|\s+)/, "")
            if (rest.length > 0)
                body = rest.charAt(0).toUpperCase() + rest.slice(1)
        }
        if ((data.state || "") === "unknown")
            body = body.replace(/\s*·\s*outcome unknown$/i, "")
        if (p.length > 0 && body.toLowerCase().endsWith(" · " + p.toLowerCase())) {
            const trimmed = body.slice(0, body.length - p.length - 3).trim()
            if (trimmed.length > 0)
                body = trimmed
        }
        if (b.length > 0)
            body += "  ·  " + b
        return body
    }

    Keys.onEscapePressed: {
        if (tray && tray.trayOpen)
            tray.closeTray()
    }

    Rectangle {
        id: card
        anchors.fill: parent
        anchors.margins: 2
        radius: tray && tray.trayOpen ? 15 : 9
        color: tray && tray.trayOpen ? root.panel : root.toastPanel
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.10)
        clip: true

        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: card.radius - 1
            color: "transparent"
            border.width: 1
            border.color: Qt.rgba(0, 0, 0, 0.35)
        }

        Rectangle {
            id: toast
            anchors.fill: parent
            anchors.margins: 1
            radius: card.radius - 1
            visible: tray && !tray.trayOpen
            color: toastArea.containsMouse ? Qt.lighter(root.toastPanel, 1.12) : "transparent"

            Rectangle {
                id: statusDot
                width: 7
                height: 7
                radius: width / 2
                anchors.left: parent.left
                anchors.leftMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                color: tray ? tray.bubbleColor : root.quiet
            }

            Text {
                id: toastChevron
                anchors.right: parent.right
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                text: "›"
                textFormat: Text.PlainText
                font.pixelSize: 15
                font.weight: Font.Medium
                color: toastArea.containsMouse ? root.ink : root.muted
                opacity: toastArea.containsMouse ? 0.95 : 0.6
            }

            Text {
                anchors.left: statusDot.right
                anchors.leftMargin: 8
                anchors.right: toastChevron.left
                anchors.rightMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                text: tray ? tray.bubbleTitle : ""
                textFormat: Text.PlainText
                font.pixelSize: 13
                font.weight: Font.DemiBold
                color: root.ink
                elide: Text.ElideRight
            }

            MouseArea {
                id: toastArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: tray.focusBubble()
            }
        }

        // Full Activity Tray
        Item {
            id: trayPanel
            anchors.fill: parent
            anchors.margins: 12
            visible: tray && tray.trayOpen

            Item {
                id: header
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 32

                Row {
                    anchors.left: parent.left
                    anchors.leftMargin: 2
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Activity")
                        color: root.ink
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                    }

                    Rectangle {
                        id: countPill
                        visible: tray && tray.unreadCount > 0
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(20, countLabel.implicitWidth + 10)
                        height: 18
                        radius: 9
                        color: root.tint(
                            tray && tray.sessions.length > 0 ? tray.colorFor(tray.sessions[0].state) : "#f59e0b",
                            0.18)

                        Text {
                            id: countLabel
                            anchors.centerIn: parent
                            text: tray ? tray.unreadCount : 0
                            color: tray && tray.sessions.length > 0
                                   ? tray.colorFor(tray.sessions[0].state)
                                   : "#f59e0b"
                            font.pixelSize: 11
                            font.weight: Font.Bold
                        }
                    }
                }

                Row {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 4

                    Rectangle {
                        visible: tray && tray.hasReadSessions
                        width: clearLabel.implicitWidth + 14
                        height: 24
                        radius: 6
                        color: clearArea.containsMouse ? Qt.rgba(1, 1, 1, 0.08) : "transparent"

                        Text {
                            id: clearLabel
                            anchors.centerIn: parent
                            text: qsTr("Clear read")
                            color: clearArea.containsMouse ? root.ink : root.quiet
                            font.pixelSize: 11
                            font.weight: Font.Medium
                        }
                        MouseArea {
                            id: clearArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: tray.clearRead()
                        }
                    }

                    Rectangle {
                        width: 24
                        height: 24
                        radius: 6
                        color: closeArea.containsMouse ? Qt.rgba(1, 1, 1, 0.08) : "transparent"

                        Text {
                            anchors.centerIn: parent
                            text: "✕"
                            color: closeArea.containsMouse ? root.ink : root.muted
                            font.pixelSize: 11
                        }
                        MouseArea {
                            id: closeArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: tray.closeTray()
                        }
                    }
                }
            }

            Rectangle {
                id: divider
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: header.bottom
                anchors.topMargin: 4
                height: 1
                color: root.line
                opacity: 0.75
            }

            ListView {
                id: list
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: divider.bottom
                anchors.bottom: footer.top
                anchors.topMargin: 8
                anchors.bottomMargin: 8
                clip: true
                spacing: 4
                model: tray ? tray.sessions : []
                boundsBehavior: Flickable.StopAtBounds

                delegate: Item {
                    id: row
                    required property var modelData
                    readonly property string stateColor: tray ? tray.colorFor(modelData.state) : "#7e8d83"
                    readonly property bool isUnread: modelData.unread === true
                    readonly property bool hovered: rowArea.containsMouse || dismissArea.containsMouse
                    width: ListView.view.width
                    height: 64

                    Rectangle {
                        anchors.fill: parent
                        radius: 10
                        color: row.hovered ? root.surfaceHover
                             : row.isUnread ? root.surface
                                            : Qt.rgba(1, 1, 1, 0.015)
                        border.width: 1
                        border.color: row.hovered ? Qt.rgba(1, 1, 1, 0.10)
                                    : row.isUnread ? Qt.rgba(1, 1, 1, 0.05)
                                                   : "transparent"
                    }

                    Rectangle {
                        visible: row.isUnread
                        width: 3
                        radius: 2
                        anchors.left: parent.left
                        anchors.leftMargin: 5
                        anchors.top: parent.top
                        anchors.topMargin: 10
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 10
                        color: row.stateColor
                    }

                    MouseArea {
                        id: rowArea
                        anchors.fill: parent
                        anchors.rightMargin: 32
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: tray.focusSession(row.modelData.id)
                    }

                    Item {
                        anchors.left: parent.left
                        anchors.leftMargin: row.isUnread ? 15 : 12
                        anchors.right: dismiss.left
                        anchors.rightMargin: 8
                        anchors.top: parent.top
                        anchors.topMargin: 9
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 9

                        // Line 1: Agent · Project   [WS N] [Status Pill] age
                        Item {
                            id: topLine
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            height: 20

                            Row {
                                id: rightMeta
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 5

                                Rectangle {
                                    visible: (row.modelData.workspace || "").length > 0
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: wsLabel.implicitWidth + 8
                                    height: 17
                                    radius: 5
                                    color: Qt.rgba(1, 1, 1, 0.04)
                                    border.width: 1
                                    border.color: root.line

                                    Text {
                                        id: wsLabel
                                        anchors.centerIn: parent
                                        text: qsTr("WS %1").arg(row.modelData.workspace || "")
                                        textFormat: Text.PlainText
                                        color: root.quiet
                                        font.pixelSize: 10
                                        font.weight: Font.Medium
                                    }
                                }

                                Rectangle {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: statusLabel.implicitWidth + 10
                                    height: 17
                                    radius: 8.5
                                    color: root.tint(row.stateColor, 0.16)

                                    Text {
                                        id: statusLabel
                                        anchors.centerIn: parent
                                        text: row.modelData.status
                                        textFormat: Text.PlainText
                                        color: row.stateColor
                                        font.pixelSize: 10
                                        font.weight: Font.DemiBold
                                    }
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: row.modelData.age
                                    textFormat: Text.PlainText
                                    color: root.muted
                                    font.pixelSize: 10
                                }
                            }

                            Row {
                                anchors.left: parent.left
                                anchors.right: rightMeta.left
                                anchors.rightMargin: 8
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 6

                                Rectangle {
                                    width: 7
                                    height: 7
                                    radius: 4
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: row.stateColor
                                }

                                Text {
                                    id: agentTitle
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: row.modelData.label
                                    textFormat: Text.PlainText
                                    color: root.ink
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                    width: Math.min(implicitWidth, parent.width - 13)
                                    elide: Text.ElideRight
                                }

                                Text {
                                    visible: (row.modelData.project || "").length > 0
                                             && parent.width - agentTitle.width - 19 > 28
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "· " + (row.modelData.project || "")
                                    textFormat: Text.PlainText
                                    color: root.muted
                                    font.pixelSize: 11
                                    width: Math.max(0, parent.width - agentTitle.width - 19)
                                    elide: Text.ElideRight
                                }
                            }
                        }

                        // Line 2: Clean readable detail
                        Text {
                            id: urlHint
                            visible: (row.modelData.url || "").length > 0
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            text: "↗"
                            textFormat: Text.PlainText
                            color: row.hovered ? root.ink : root.muted
                            font.pixelSize: 11
                        }

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 13
                            anchors.right: urlHint.visible ? urlHint.left : parent.right
                            anchors.rightMargin: urlHint.visible ? 6 : 0
                            anchors.bottom: parent.bottom
                            text: root.displayDetail(row.modelData)
                            textFormat: Text.PlainText
                            color: row.isUnread ? root.quiet : root.muted
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }

                    Rectangle {
                        id: dismiss
                        width: 22
                        height: 22
                        radius: 6
                        anchors.right: parent.right
                        anchors.rightMargin: 6
                        anchors.verticalCenter: parent.verticalCenter
                        color: dismissArea.containsMouse ? Qt.rgba(1, 1, 1, 0.12) : "transparent"

                        Text {
                            anchors.centerIn: parent
                            text: "✕"
                            color: dismissArea.containsMouse ? root.ink : root.muted
                            opacity: row.hovered ? 1.0 : 0.45
                            font.pixelSize: 10
                        }
                        MouseArea {
                            id: dismissArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: tray.dismissSession(row.modelData.id)
                        }
                    }
                }
            }

            Item {
                id: empty
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: divider.bottom
                anchors.bottom: footer.top
                visible: !tray || tray.sessions.length === 0

                Column {
                    anchors.centerIn: parent
                    spacing: 4
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: qsTr("All caught up")
                        color: root.ink
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: qsTr("Updates from agents, jobs, and workflows appear here.")
                        color: root.muted
                        font.pixelSize: 11
                    }
                }
            }

            Item {
                id: footer
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 30

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    height: 1
                    color: root.line
                    opacity: 0.75
                }

                Row {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    spacing: 6

                    Rectangle {
                        width: muteRow.implicitWidth + 14
                        height: 24
                        radius: 6
                        color: muteArea.containsMouse
                               ? Qt.rgba(1, 1, 1, 0.08)
                               : (tray && tray.muted ? root.tint("#f59e0b", 0.14) : "transparent")

                        Row {
                            id: muteRow
                            anchors.centerIn: parent
                            spacing: 5
                            Rectangle {
                                width: 6
                                height: 6
                                radius: 3
                                anchors.verticalCenter: parent.verticalCenter
                                color: tray && tray.muted ? "#f59e0b" : root.muted
                            }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: tray && tray.muted ? qsTr("Notifications muted") : qsTr("Mute notifications")
                                color: tray && tray.muted ? "#f59e0b"
                                     : muteArea.containsMouse ? root.ink : root.quiet
                                font.pixelSize: 11
                                font.weight: Font.Medium
                            }
                        }
                        MouseArea {
                            id: muteArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: tray.toggleMute()
                        }
                    }

                    Rectangle {
                        visible: tray && tray.systemDnd
                        width: dndLabel.implicitWidth + 12
                        height: 20
                        radius: 5
                        anchors.verticalCenter: parent.verticalCenter
                        color: Qt.rgba(1, 1, 1, 0.05)
                        border.width: 1
                        border.color: root.line

                        Text {
                            id: dndLabel
                            anchors.centerIn: parent
                            text: qsTr("Omarchy DND")
                            color: root.quiet
                            font.pixelSize: 10
                            font.weight: Font.Medium
                        }
                    }
                }

                Text {
                    visible: tray && tray.sessions.length > 0
                    anchors.right: parent.right
                    anchors.rightMargin: 2
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 5
                    text: qsTr("Click row to jump")
                    color: root.muted
                    font.pixelSize: 10
                }
            }
        }
    }
}
