import QtQuick

Item {
    id: root

    readonly property color panel: "#202923"
    readonly property color line: "#37413b"
    readonly property color ink: "#edf1ec"
    readonly property color quiet: "#adb9b0"
    readonly property color muted: "#7d8b82"
    readonly property color accent: tray ? tray.accent : "#ffd60a"

    Rectangle {
        id: card
        anchors.fill: parent
        anchors.margins: 2
        radius: 16
        color: root.panel
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.08)

        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: 15
            color: "transparent"
            border.width: 1
            border.color: Qt.rgba(0, 0, 0, 0.35)
        }

        Item {
            id: bubble
            anchors.fill: parent
            visible: tray && !tray.trayOpen
            anchors.margins: 14

            Rectangle {
                id: bubbleDot
                width: 9
                height: 9
                radius: 5
                color: tray ? tray.bubbleColor : "#f59e0b"
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.topMargin: 6
            }

            Text {
                id: bubbleTitle
                anchors.left: bubbleDot.right
                anchors.leftMargin: 10
                anchors.right: parent.right
                text: tray ? tray.bubbleTitle : ""
                color: root.ink
                font.pixelSize: 14
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            Text {
                anchors.left: bubbleTitle.left
                anchors.right: parent.right
                anchors.top: bubbleTitle.bottom
                anchors.topMargin: 5
                text: tray ? tray.bubbleDetail : ""
                color: root.quiet
                font.pixelSize: 12
                elide: Text.ElideRight
            }

            Text {
                anchors.left: bubbleTitle.left
                anchors.bottom: parent.bottom
                text: qsTr("Click to open activity")
                color: root.accent
                font.pixelSize: 11
                font.weight: Font.Medium
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: tray.openBubbleTray()
            }
        }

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
                height: 34

                Text {
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Agent activity")
                    color: root.ink
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                }

                Rectangle {
                    id: countPill
                    anchors.left: parent.left
                    anchors.leftMargin: 118
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(22, countLabel.implicitWidth + 12)
                    height: 20
                    radius: 10
                    color: tray && tray.unreadCount > 0 ? Qt.rgba(0.96, 0.62, 0.04, 0.16)
                                                       : Qt.rgba(1, 1, 1, 0.05)
                    Text {
                        id: countLabel
                        anchors.centerIn: parent
                        text: tray ? tray.unreadCount : 0
                        color: tray && tray.unreadCount > 0 ? "#f59e0b" : root.muted
                        font.pixelSize: 11
                        font.weight: Font.Bold
                    }
                }

                Row {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 6

                    Rectangle {
                        width: clearLabel.implicitWidth + 16
                        height: 24
                        radius: 7
                        color: clearArea.containsMouse ? Qt.rgba(1, 1, 1, 0.08) : "transparent"
                        Text {
                            id: clearLabel
                            anchors.centerIn: parent
                            text: qsTr("Clear read")
                            color: root.quiet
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
                        radius: 7
                        color: closeArea.containsMouse ? Qt.rgba(1, 1, 1, 0.08) : "transparent"
                        Text {
                            anchors.centerIn: parent
                            text: "✕"
                            color: root.muted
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
                anchors.topMargin: 2
                height: 1
                color: root.line
                opacity: 0.8
            }

            ListView {
                id: list
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: divider.bottom
                anchors.bottom: footer.top
                anchors.topMargin: 6
                clip: true
                spacing: 2
                model: tray ? tray.sessions : []
                boundsBehavior: Flickable.StopAtBounds

                delegate: Item {
                    id: row
                    required property var modelData
                    width: ListView.view.width
                    height: 58

                    Rectangle {
                        anchors.fill: parent
                        radius: 10
                        color: rowArea.containsMouse ? Qt.rgba(1, 1, 1, 0.05) : "transparent"
                    }

                    Rectangle {
                        id: dot
                        width: 8
                        height: 8
                        radius: 4
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.top: parent.top
                        anchors.topMargin: 21
                        color: tray.colorFor(row.modelData.state)
                    }

                    Column {
                        anchors.left: dot.right
                        anchors.leftMargin: 10
                        anchors.right: dismiss.left
                        anchors.rightMargin: 6
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 3

                        Item {
                            width: parent.width
                            height: 17
                            Text {
                                id: title
                                anchors.left: parent.left
                                anchors.right: parent.right
                                text: row.modelData.label
                                color: root.ink
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }
                        }

                        Item {
                            width: parent.width
                            height: 14
                            Text {
                                anchors.left: parent.left
                                anchors.right: age.left
                                anchors.rightMargin: 8
                                text: {
                                    const s = row.modelData
                                    let value = s.status
                                    if (s.project)
                                        value += " · " + s.project
                                    if (s.detail)
                                        value += " — " + s.detail
                                    return value
                                }
                                color: root.quiet
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                            Text {
                                id: age
                                anchors.right: parent.right
                                text: row.modelData.age
                                color: root.muted
                                font.pixelSize: 10
                            }
                        }
                    }

                    Rectangle {
                        id: dismiss
                        width: 22
                        height: 22
                        radius: 6
                        anchors.right: parent.right
                        anchors.rightMargin: 4
                        anchors.verticalCenter: parent.verticalCenter
                        color: dismissArea.containsMouse ? Qt.rgba(1, 1, 1, 0.08) : "transparent"
                        Text {
                            anchors.centerIn: parent
                            text: "✕"
                            color: dismissArea.containsMouse ? root.ink : root.muted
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

                    MouseArea {
                        id: rowArea
                        anchors.fill: parent
                        anchors.rightMargin: 30
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: tray.focusSession(row.modelData.id)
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
                    spacing: 6
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "󰅶"
                        color: root.muted
                        font.pixelSize: 22
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: qsTr("No agent activity right now")
                        color: root.quiet
                        font.pixelSize: 12
                    }
                }
            }

            Item {
                id: footer
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 26

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    height: 1
                    color: root.line
                    opacity: 0.8
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    width: muteLabel.implicitWidth + 26
                    height: 22
                    radius: 7
                    color: muteArea.containsMouse ? Qt.rgba(1, 1, 1, 0.06) : "transparent"
                    Text {
                        id: muteLabel
                        anchors.centerIn: parent
                        text: tray && tray.muted ? qsTr("Unmute notifications") : qsTr("Mute notifications")
                        color: root.muted
                        font.pixelSize: 11
                    }
                    MouseArea {
                        id: muteArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: tray.toggleMute()
                    }
                }

                Text {
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 3
                    text: qsTr("Click a row to jump to its window")
                    color: root.muted
                    font.pixelSize: 10
                }
            }
        }
    }
}
