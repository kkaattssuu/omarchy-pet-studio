pragma ComponentBehavior: Bound
import QtQuick
import qs.Commons as Commons
import qs.Ui as Ui
import "." as Local

Ui.BarWidget {
    id: root
    moduleName: "io.github.vuhungthang.pet-studio"

    readonly property Local.Panel details: panelLoader.item as Local.Panel
    readonly property bool opened: details?.opened ?? false
    readonly property bool popoutSwitchClosing: details?.popoutSwitchClosing ?? false

    function open() { details?.open() }
    function close() { details?.close() }
    function toggle() { details?.toggle() }
    function closeForPopoutSwitch() { details?.closeForPopoutSwitch() }

    implicitWidth: button.implicitWidth
    implicitHeight: button.implicitHeight

    Commons.Translations {
        id: strings
        directory: Qt.resolvedUrl("i18n")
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
        tooltipText: strings.t("name")
        onPressed: function(buttonCode) {
            if (buttonCode === Qt.LeftButton)
                root.toggle()
        }
    }
}
