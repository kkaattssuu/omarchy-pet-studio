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

                Text {
                    textFormat: Text.PlainText
                    text: strings.t("name")
                    color: root.barForeground
                    font.family: Commons.Style.font.family
                    font.pixelSize: Commons.Style.font.subtitle
                    font.bold: true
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
