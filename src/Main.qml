import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Templates as T
import PetStudio

ApplicationWindow {
    id: root
    property bool showPreferencesOnOpen: false
    property string initialPreferencesPage: ""
    property real initialPreferencesScroll: 0
    property string initialDialog: ""
    Component.onCompleted: {
        studio.trackOverlay()
        if (initialDialog === "import") {
            importDialog.open()
        } else if (initialDialog === "generate") {
            openGenerator()
        } else if (initialDialog === "delete") {
            if (deletePath.length === 0 && studio.pets.length > 0) {
                deleteName = studio.pets[0].name
                deletePath = studio.pets[0].path
            }
            deleteDialog.open()
        }
        if (showPreferencesOnOpen && initialDialog === "")
            preferences.openPage(initialPreferencesPage)
    }
    width: 860
    height: 670
    minimumWidth: 720
    minimumHeight: 535
    title: qsTr("Omarchy Pet Studio")
    visible: true
    color: "#151a18"
    font.family: "sans-serif"

    readonly property color accent: studio.accent
    readonly property color accentText: 0.213 * accent.r + 0.715 * accent.g + 0.072 * accent.b > 0.56
                                       ? "#151a18" : "#ffffff"
    readonly property color ink: "#edf1ec"
    readonly property color quiet: "#adb9b0"
    readonly property color muted: "#7d8b82"
    readonly property color line: "#37413b"
    readonly property color panel: "#202923"
    readonly property color stageColor: "#171e1a"
    readonly property var activePet: studio.pets.find(pet => pet.path === studio.active) || null
    property string deletePath: ""
    property string deleteName: ""

    function openImport() { importDialog.open() }
    function openGenerator() {
        if (studio.generation.phase === "")
            studio.refreshAgents()
        generateDialog.open()
    }
    Material.theme: Material.Dark
    Material.accent: studio.accent

    component StudioButton: Button {
        id: control
        implicitHeight: 36
        leftPadding: 12
        rightPadding: 12
        font.pixelSize: 13
        font.weight: Font.DemiBold
        property bool danger: false

        contentItem: Label {
            text: control.text
            textFormat: Text.PlainText
            font: control.font
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: control.highlighted && control.enabled ? root.accentText
                 : control.danger && control.enabled ? "#ffb2aa" : root.ink
            opacity: control.enabled ? 1 : 0.48
        }
        background: Rectangle {
            implicitWidth: 58
            implicitHeight: 36
            radius: 7
            color: control.highlighted && control.enabled
                   ? (control.down ? Qt.darker(root.accent, 1.16) : control.hovered ? Qt.lighter(root.accent, 1.08) : root.accent)
                   : control.danger && control.hovered && control.enabled ? Qt.rgba(1, 0.35, 0.3, 0.12)
                   : control.hovered && control.enabled ? root.panel : "transparent"
            border.color: control.visualFocus ? root.ink
                        : control.highlighted && control.enabled ? root.accent
                        : control.danger ? "#7d3b34" : root.line
        }
    }

    component StudioGhostButton: T.Button {
        id: ghost
        implicitHeight: 28
        implicitWidth: Math.max(28, contentItem.implicitWidth + leftPadding + rightPadding)
        leftPadding: 8
        rightPadding: 8
        topPadding: 0
        bottomPadding: 0
        hoverEnabled: true
        font.pixelSize: 12
        font.weight: Font.DemiBold
        property bool subtle: false
        property bool danger: false

        contentItem: Label {
            text: ghost.text
            textFormat: Text.PlainText
            font: ghost.font
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: ghost.danger && ghost.hovered && ghost.enabled ? "#ffb2aa"
                 : ghost.hovered && ghost.enabled ? root.ink
                 : ghost.subtle ? root.muted : root.quiet
            opacity: ghost.enabled ? 1 : 0.45
        }
        background: Rectangle {
            radius: 6
            color: ghost.danger && ghost.hovered && ghost.enabled ? Qt.rgba(1, 0.35, 0.3, 0.14)
                 : ghost.down && ghost.enabled ? Qt.rgba(1, 1, 1, 0.08)
                 : ghost.hovered && ghost.enabled ? Qt.rgba(1, 1, 1, 0.05) : "transparent"
            border.width: ghost.visualFocus ? 1 : 0
            border.color: root.ink
        }
    }

    component PreferenceLink: T.ItemDelegate {
        id: link
        required property string title
        required property string detail
        Layout.fillWidth: true
        implicitHeight: 60
        leftPadding: 14
        rightPadding: 14
        hoverEnabled: true
        Accessible.name: title
        Accessible.description: detail

        background: Rectangle {
            radius: 9
            color: link.hovered ? Qt.lighter(root.stageColor, 1.15) : root.stageColor
            border.color: link.visualFocus || link.hovered ? root.accent : root.line
        }

        contentItem: RowLayout {
            spacing: 12
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                Label {
                    Layout.fillWidth: true
                    text: link.title
                    color: root.ink
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                }
                Label {
                    Layout.fillWidth: true
                    text: link.detail
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: root.quiet
                    font.pixelSize: 12
                }
            }
            Label {
                text: "›"
                color: root.quiet
                font.pixelSize: 20
            }
        }
    }

    component StudioComboBox: T.ComboBox {
        id: combo
        property string placeholderText: ""

        implicitWidth: 160
        implicitHeight: 36
        leftPadding: 0
        rightPadding: 28
        topPadding: 0
        bottomPadding: 0
        topInset: 0
        bottomInset: 0
        leftInset: 0
        rightInset: 0
        hoverEnabled: true
        font.pixelSize: 13
        selectTextByMouse: true

        delegate: T.ItemDelegate {
            id: itemDelegate
            required property var modelData
            required property int index
            width: ListView.view ? ListView.view.width : combo.width
            implicitHeight: 32
            leftPadding: 10
            rightPadding: 10
            highlighted: combo.highlightedIndex === index
            hoverEnabled: combo.hoverEnabled

            readonly property string labelText: {
                if (combo.textRole && modelData && typeof modelData === "object" && modelData[combo.textRole] !== undefined)
                    return String(modelData[combo.textRole])
                return String(modelData ?? "")
            }

            contentItem: Label {
                text: itemDelegate.labelText
                textFormat: Text.PlainText
                font.pixelSize: 13
                font.weight: combo.currentIndex === itemDelegate.index ? Font.DemiBold : Font.Normal
                color: combo.currentIndex === itemDelegate.index ? root.accent : root.ink
                elide: Text.ElideMiddle
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                radius: 6
                color: itemDelegate.highlighted || itemDelegate.hovered
                       ? Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.15)
                       : "transparent"
            }
        }

        indicator: Canvas {
            id: chevronCanvas
            x: combo.width - width - 10
            y: Math.round((combo.height - height) / 2)
            width: 10
            height: 6
            opacity: combo.enabled ? 0.85 : 0.35
            property color strokeColor: combo.hovered || combo.popup.visible ? root.quiet : root.muted
            onStrokeColorChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                ctx.strokeStyle = strokeColor
                ctx.lineWidth = 1.5
                ctx.lineCap = "round"
                ctx.lineJoin = "round"
                ctx.beginPath()
                ctx.moveTo(1, 1)
                ctx.lineTo(5, 5)
                ctx.lineTo(9, 1)
                ctx.stroke()
            }
        }

        contentItem: T.TextField {
            id: comboField
            leftPadding: 11
            rightPadding: 4
            topPadding: 0
            bottomPadding: 0
            text: combo.editable ? combo.editText : combo.displayText
            enabled: combo.editable && combo.enabled
            autoScroll: combo.editable
            readOnly: combo.down || !combo.editable
            inputMethodHints: combo.inputMethodHints
            validator: combo.validator
            selectByMouse: combo.selectTextByMouse
            font: combo.font
            color: root.ink
            opacity: combo.enabled ? 1 : 0.48
            selectionColor: root.accent
            selectedTextColor: root.accentText
            verticalAlignment: Text.AlignVCenter
            clip: true

            Label {
                anchors.fill: parent
                anchors.leftMargin: parent.leftPadding
                anchors.rightMargin: parent.rightPadding
                visible: combo.editable && comboField.text.length === 0 && combo.placeholderText.length > 0
                text: combo.placeholderText
                textFormat: Text.PlainText
                font: combo.font
                color: root.muted
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }
        }

        background: Rectangle {
            implicitWidth: 160
            implicitHeight: 36
            radius: 8
            color: root.stageColor
            border.width: (combo.activeFocus || comboField.activeFocus || combo.popup.visible) ? 2 : 1
            border.color: (combo.activeFocus || comboField.activeFocus || combo.popup.visible) ? root.accent
                        : combo.hovered && combo.enabled ? root.quiet : root.line
        }

        popup: T.Popup {
            y: combo.height + 4
            width: combo.width
            height: Math.min(contentItem.implicitHeight + topPadding + bottomPadding, 240)
            topMargin: 8
            bottomMargin: 8
            padding: 4
            modal: false
            focus: false

            contentItem: ListView {
                clip: true
                implicitHeight: contentHeight
                model: combo.popup.visible ? combo.delegateModel : null
                currentIndex: combo.highlightedIndex
                highlightMoveDuration: 0
                boundsBehavior: Flickable.StopAtBounds
                ScrollIndicator.vertical: ScrollIndicator {}
            }

            background: Rectangle {
                color: root.panel
                border.color: root.line
                radius: 9
            }
        }
    }

    component StudioCheckBox: T.CheckBox {
        id: box
        property string description: ""
        leftPadding: indicator.width + spacing
        rightPadding: 0
        topPadding: 3
        bottomPadding: 3
        spacing: 10
        hoverEnabled: true
        font.pixelSize: 13
        implicitWidth: leftPadding + contentColumn.implicitWidth + rightPadding
        implicitHeight: Math.max(indicator.height, contentColumn.implicitHeight) + topPadding + bottomPadding

        indicator: Rectangle {
            x: 0
            y: box.description.length > 0
               ? box.topPadding + 1
               : box.topPadding + Math.max(0, Math.round((box.availableHeight - height) / 2))
            width: 18
            height: 18
            radius: 5
            color: box.checked ? root.accent : root.stageColor
            border.width: box.visualFocus ? 2 : 1
            border.color: box.visualFocus ? root.ink
                        : box.checked ? root.accent
                        : box.hovered && box.enabled ? root.quiet : root.line
            opacity: box.enabled ? 1 : 0.45

            Canvas {
                anchors.fill: parent
                visible: box.checked
                property color strokeColor: root.accentText
                onVisibleChanged: if (visible) requestPaint()
                onStrokeColorChanged: if (visible) requestPaint()
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    ctx.strokeStyle = strokeColor
                    ctx.lineWidth = 2.0
                    ctx.lineCap = "round"
                    ctx.lineJoin = "round"
                    ctx.beginPath()
                    ctx.moveTo(4.5, 9.2)
                    ctx.lineTo(7.7, 12.4)
                    ctx.lineTo(13.5, 5.8)
                    ctx.stroke()
                }
            }
        }

        contentItem: ColumnLayout {
            id: contentColumn
            spacing: 2
            Label {
                Layout.fillWidth: true
                text: box.text
                textFormat: Text.PlainText
                font: box.font
                color: box.enabled ? root.ink : root.muted
                wrapMode: Text.WordWrap
            }
            Label {
                Layout.fillWidth: true
                visible: box.description.length > 0
                text: box.description
                textFormat: Text.PlainText
                font.pixelSize: 11
                color: root.muted
                wrapMode: Text.WordWrap
            }
        }
    }

    component StudioSectionCard: Rectangle {
        id: sectionCard
        property string title: ""
        default property alias contents: cardBody.data
        Layout.fillWidth: true
        implicitHeight: cardColumn.implicitHeight + 22
        radius: 10
        color: root.stageColor
        border.width: 1
        border.color: root.line

        ColumnLayout {
            id: cardColumn
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 11
            spacing: 6

            Label {
                visible: sectionCard.title.length > 0
                Layout.fillWidth: true
                text: sectionCard.title
                textFormat: Text.PlainText
                color: root.muted
                font.pixelSize: 11
                font.weight: Font.Bold
                font.letterSpacing: 0.7
            }

            ColumnLayout {
                id: cardBody
                Layout.fillWidth: true
                spacing: 6
            }
        }
    }

    Shortcut {
        sequence: "Ctrl+Q"
        context: Qt.ApplicationShortcut
        onActivated: root.close()
    }

    Shortcut { sequence: "Ctrl+I"; onActivated: root.openImport() }
    Shortcut { sequence: "Ctrl+N"; onActivated: root.openGenerator() }
    Shortcut { sequence: "Ctrl+,"; onActivated: preferences.openPage("") }

    onClosing: function(event) {
        if (studio.busy) {
            event.accepted = false
            closePrompt.open()
        }
    }

    Dialog {
        id: preferences
        objectName: "preferencesDialog"
        anchors.centerIn: parent
        width: Math.min(600, root.width - 48)
        height: Math.min(540, root.height - 44)
        leftPadding: 20
        rightPadding: 20
        topPadding: 10
        bottomPadding: 0
        modal: true
        enter: Transition {}
        exit: Transition {}

        property string selectedAgentId: ""
        property var modelOptions: []
        readonly property var configurableAgents: studio.agents.filter(item => item.supportsModel)
        readonly property var defaultHook: studio.hookAgents.find(item => item.id === studio.omarchyAgent) || null
        readonly property var detectedHooks: studio.hookAgents.filter(item => item.detected)
        readonly property int unconnectedInstallableCount: detectedHooks.filter(item => item.installable && !item.installed).length

        property string page: ""
        readonly property var pageTitles: ({
            pet: qsTr("Pet appearance"),
            notifications: qsTr("Notifications"),
            connections: qsTr("Agent connections"),
            models: qsTr("Generation models"),
            workflows: qsTr("Workflows")
        })
        readonly property var notificationModes: [qsTr("Only when window is unfocused"), qsTr("Always"), qsTr("Off")]
        readonly property int connectedAgentCount: studio.hookAgents.filter(item => item.installable && item.installed).length
        readonly property string petSummary: {
            let parts = [qsTr("%1 px").arg(studio.petWidth), corner.displayText]
            if (studio.notificationSettings.followActiveMonitor)
                parts.push(qsTr("Active monitor"))
            const hover = studio.notificationSettings.hoverBehavior || "normal"
            if (hover === "fade")
                parts.push(qsTr("Fade on hover"))
            else if (hover === "dodge")
                parts.push(qsTr("Dodge on hover"))
            return parts.join(" · ")
        }
        readonly property string notificationsSummary: {
            const base = notificationModes[studio.notificationSettings.mode] || ""
            return studio.notificationSettings.respectSystemDnd
                   ? qsTr("%1 · Respects DND").arg(base)
                   : base
        }
        readonly property string workflowsSummary: {
            let parts = []
            if (studio.shellIntegration)
                parts.push(qsTr("Terminal tracking"))
            if (studio.notificationSettings.watchLocalModels)
                parts.push(qsTr("Local models"))
            if (studio.notificationSettings.watchAgentQuotas)
                parts.push(qsTr("Quotas"))
            if (studio.notificationSettings.reactToReminders)
                parts.push(qsTr("Reminders"))
            if (studio.notificationSettings.showDictationCue)
                parts.push(qsTr("Dictation"))
            const hooks = Object.values(studio.omarchyHooks || {}).filter(v => v === true).length
            if (hooks > 0)
                parts.push(hooks === 1 ? qsTr("1 hook") : qsTr("%1 hooks").arg(hooks))
            if (parts.length === 0)
                return qsTr("All off")
            if (parts.length <= 3)
                return parts.join(" · ")
            return parts.slice(0, 2).join(" · ") + qsTr(" · +%1 more").arg(parts.length - 2)
        }

        function showPage(nextPage) {
            if (page === "models")
                commitModelEdit()
            page = nextPage
            prefScroll.contentItem.contentY = 0
        }

        function openPage(nextPage) {
            showPage(nextPage)
            open()
        }

        function openForAgent(agentId) {
            showPage("models")
            if (agentId)
                selectedAgentId = agentId
            open()
        }

        function syncModelState(loadRemote) {
            const list = configurableAgents
            if (list.length === 0) {
                selectedAgentId = ""
                prefAgentSelect.currentIndex = -1
                modelOptions = []
                modelInput.currentIndex = -1
                modelInput.editText = ""
                return
            }
            let idx = list.findIndex(item => item.id === selectedAgentId)
            if (idx < 0 && studio.omarchyAgent.length > 0)
                idx = list.findIndex(item => item.id === studio.omarchyAgent)
            if (idx < 0)
                idx = 0
            selectedAgentId = list[idx].id
            if (prefAgentSelect.currentIndex !== idx)
                prefAgentSelect.currentIndex = idx
            modelOptions = studio.modelSuggestions(selectedAgentId)
            const saved = studio.agentModel(selectedAgentId)
            const savedIdx = modelOptions.indexOf(saved)
            modelInput.currentIndex = savedIdx
            if (modelInput.editText !== saved)
                modelInput.editText = saved
            if (loadRemote)
                studio.loadModelsForAgent(selectedAgentId)
        }

        function commitModelEdit() {
            if (selectedAgentId.length === 0)
                return
            const next = modelInput.editText.trim()
            if (next !== studio.agentModel(selectedAgentId))
                studio.setAgentModel(selectedAgentId, next)
        }

        onOpened: {
            studio.refreshAgents()
            studio.refreshHooks()
            syncModelState(true)
            if (root.initialPreferencesScroll > 0) {
                Qt.callLater(function() {
                    const maxScroll = Math.max(0, prefScroll.contentItem.contentHeight - prefScroll.availableHeight)
                    prefScroll.contentItem.contentY = Math.min(root.initialPreferencesScroll, maxScroll)
                })
            }
        }

        Connections {
            target: studio
            function onAgentsChanged() {
                if (preferences.visible)
                    preferences.syncModelState(false)
            }
            function onModelSuggestionsChanged(agentId) {
                if (!preferences.visible || agentId !== preferences.selectedAgentId)
                    return
                const typed = modelInput.editText
                preferences.modelOptions = studio.modelSuggestions(agentId)
                if (!modelInput.activeFocus) {
                    const saved = studio.agentModel(agentId)
                    modelInput.currentIndex = preferences.modelOptions.indexOf(saved)
                    modelInput.editText = saved
                } else {
                    modelInput.currentIndex = preferences.modelOptions.indexOf(typed)
                    if (modelInput.editText !== typed)
                        modelInput.editText = typed
                }
            }
        }

        background: Rectangle {
            color: root.panel
            border.color: root.line
            radius: 14
        }

        Overlay.modal: Rectangle { color: "#990b100d" }

        header: Item {
            implicitHeight: prefHeaderRow.implicitHeight + 22
            RowLayout {
                id: prefHeaderRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.leftMargin: 20
                anchors.rightMargin: 16
                anchors.topMargin: 18
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: preferences.pageTitles[preferences.page] || qsTr("Desktop pet preferences")
                    color: root.ink
                    font.pixelSize: 19
                    font.weight: Font.DemiBold
                }
                StudioGhostButton {
                    implicitWidth: 28
                    implicitHeight: 28
                    leftPadding: 0
                    rightPadding: 0
                    subtle: true
                    text: "✕"
                    font.pixelSize: 13
                    font.weight: Font.Normal
                    Accessible.name: qsTr("Close")
                    onClicked: preferences.close()
                }
            }
        }

        contentItem: ScrollView {
            id: prefScroll
            clip: true
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ScrollBar.vertical: ScrollBar {
                id: prefVBar
                policy: prefScroll.contentHeight > prefScroll.availableHeight
                        ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                implicitWidth: 6
                padding: 0
                contentItem: Rectangle {
                    implicitWidth: 6
                    radius: 3
                    opacity: prefVBar.policy === ScrollBar.AlwaysOn ? 1 : 0
                    color: prefVBar.pressed ? Qt.rgba(1, 1, 1, 0.48)
                         : prefVBar.hovered ? Qt.rgba(1, 1, 1, 0.34)
                                            : Qt.rgba(1, 1, 1, 0.22)
                }
                background: Item { implicitWidth: 6 }
            }

            ColumnLayout {
                width: prefScroll.availableWidth - (prefVBar.policy === ScrollBar.AlwaysOn ? 12 : 0)
                spacing: 0

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: preferences.page === ""
                    spacing: 8

                    PreferenceLink {
                        title: preferences.pageTitles.pet
                        detail: preferences.petSummary
                        onClicked: preferences.showPage("pet")
                    }
                    PreferenceLink {
                        title: preferences.pageTitles.notifications
                        detail: preferences.notificationsSummary
                        onClicked: preferences.showPage("notifications")
                    }
                    PreferenceLink {
                        title: preferences.pageTitles.connections
                        detail: preferences.connectedAgentCount === 1
                                ? qsTr("1 CLI agent connected")
                                : qsTr("%1 CLI agents connected").arg(preferences.connectedAgentCount)
                        onClicked: preferences.showPage("connections")
                    }
                    PreferenceLink {
                        title: preferences.pageTitles.models
                        detail: preferences.configurableAgents.length === 0
                                ? qsTr("No compatible agents detected")
                                : studio.agentModel(preferences.selectedAgentId)
                                  || qsTr("%1 default model").arg(prefAgentSelect.displayText)
                        onClicked: preferences.showPage("models")
                    }
                    PreferenceLink {
                        title: preferences.pageTitles.workflows
                        detail: preferences.workflowsSummary
                        onClicked: preferences.showPage("workflows")
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: preferences.page === "pet"
                    spacing: 10

                    StudioSectionCard {
                        title: qsTr("SIZE & POSITION")

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Label {
                                    text: qsTr("Pet size")
                                    color: root.quiet
                                    font.pixelSize: 12
                                }
                                Item { Layout.fillWidth: true }
                                Label {
                                    text: qsTr("%1 px").arg(studio.petWidth)
                                    color: root.ink
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                }
                                StudioGhostButton {
                                    visible: studio.petWidth !== 144
                                    implicitHeight: 20
                                    leftPadding: 6
                                    rightPadding: 6
                                    font.pixelSize: 11
                                    font.weight: Font.Medium
                                    subtle: true
                                    text: qsTr("Reset")
                                    onClicked: {
                                        studio.setPreferences(144, studio.reducedMotion)
                                        petSize.value = studio.petWidth
                                    }
                                }
                            }

                            Slider {
                                id: petSize
                                Layout.fillWidth: true
                                from: 72
                                to: 240
                                stepSize: 6
                                value: studio.petWidth
                                onMoved: studio.setPreferences(value, studio.reducedMotion)
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Label {
                                    text: qsTr("Screen position")
                                    color: root.quiet
                                    font.pixelSize: 12
                                }
                                Item { Layout.fillWidth: true }
                                Label {
                                    text: qsTr("Drag the pet to move it anywhere")
                                    color: root.muted
                                    font.pixelSize: 11
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10
                                StudioComboBox {
                                    id: corner
                                    Layout.fillWidth: true
                                    model: [qsTr("Top left"), qsTr("Top right"), qsTr("Bottom left"), qsTr("Bottom right")]
                                    currentIndex: studio.petCorner
                                    onActivated: studio.placeInCorner(currentIndex)
                                }
                                StudioButton {
                                    text: qsTr("Move")
                                    onClicked: studio.placeInCorner(corner.currentIndex)
                                }
                            }
                        }

                        StudioCheckBox {
                            Layout.fillWidth: true
                            text: qsTr("Follow the active monitor")
                            checked: studio.notificationSettings.followActiveMonitor
                            onToggled: studio.setNotificationSetting("followActiveMonitor", checked)
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            Label {
                                text: qsTr("On hover")
                                color: root.quiet
                                font.pixelSize: 12
                            }
                            StudioComboBox {
                                id: hoverMode
                                Layout.fillWidth: true
                                model: [qsTr("Normal"), qsTr("Fade"), qsTr("Dodge")]
                                currentIndex: Math.max(0, ["normal", "fade", "dodge"]
                                                       .indexOf(studio.notificationSettings.hoverBehavior))
                                onActivated: studio.setNotificationSetting(
                                                 "hoverBehavior",
                                                 ["normal", "fade", "dodge"][currentIndex])
                            }
                        }
                    }

                    StudioSectionCard {
                        title: qsTr("VISIBILITY & MOTION")

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            columnSpacing: 16
                            rowSpacing: 4

                            StudioCheckBox {
                                Layout.fillWidth: true
                                text: qsTr("Reduce pet motion")
                                checked: studio.reducedMotion
                                onToggled: studio.setPreferences(studio.petWidth, checked)
                            }
                            StudioCheckBox {
                                Layout.fillWidth: true
                                text: qsTr("Hide during fullscreen")
                                checked: studio.notificationSettings.hideOnFullscreen
                                onToggled: studio.setNotificationSetting("hideOnFullscreen", checked)
                            }
                            StudioCheckBox {
                                Layout.fillWidth: true
                                text: qsTr("Hide while recording")
                                checked: studio.notificationSettings.hideOnScreenRecord
                                onToggled: studio.setNotificationSetting("hideOnScreenRecord", checked)
                            }
                            StudioCheckBox {
                                Layout.fillWidth: true
                                text: qsTr("Hide during screenshots")
                                checked: studio.notificationSettings.hideOnCapture
                                onToggled: studio.setNotificationSetting("hideOnCapture", checked)
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: preferences.page === "notifications"
                    spacing: 10

                    StudioSectionCard {
                        title: qsTr("DELIVERY")

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 5

                            Label {
                                text: qsTr("Desktop notifications")
                                color: root.quiet
                                font.pixelSize: 12
                            }
                            StudioComboBox {
                                Layout.fillWidth: true
                                model: preferences.notificationModes
                                currentIndex: studio.notificationSettings.mode
                                onActivated: studio.setNotificationSetting("mode", currentIndex)
                            }
                        }

                        StudioCheckBox {
                            Layout.fillWidth: true
                            text: qsTr("Respect Omarchy Do Not Disturb")
                            description: qsTr("Silences sounds and toasts while keeping the unread badge.")
                            checked: studio.notificationSettings.respectSystemDnd
                            onToggled: studio.setNotificationSetting("respectSystemDnd", checked)
                        }
                    }

                    StudioSectionCard {
                        title: qsTr("NOTIFY ON")

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            columnSpacing: 16
                            rowSpacing: 4

                            StudioCheckBox {
                                Layout.fillWidth: true
                                text: qsTr("Needs input")
                                checked: studio.notificationSettings.notifyWaiting
                                onToggled: studio.setNotificationSetting("notifyWaiting", checked)
                            }
                            StudioCheckBox {
                                Layout.fillWidth: true
                                text: qsTr("Finished")
                                checked: studio.notificationSettings.notifyReady
                                onToggled: studio.setNotificationSetting("notifyReady", checked)
                            }
                            StudioCheckBox {
                                Layout.fillWidth: true
                                text: qsTr("Errors")
                                checked: studio.notificationSettings.notifyBlocked
                                onToggled: studio.setNotificationSetting("notifyBlocked", checked)
                            }
                            StudioCheckBox {
                                Layout.fillWidth: true
                                text: qsTr("Outcome unknown")
                                checked: studio.notificationSettings.notifyUnknown
                                onToggled: studio.setNotificationSetting("notifyUnknown", checked)
                            }
                        }
                    }

                    StudioSectionCard {
                        title: qsTr("PET & SOUND")

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            columnSpacing: 16
                            rowSpacing: 4

                            StudioCheckBox {
                                Layout.fillWidth: true
                                text: qsTr("Show pet badge & bubble")
                                checked: studio.notificationSettings.showBubble
                                onToggled: studio.setNotificationSetting("showBubble", checked)
                            }
                            StudioCheckBox {
                                Layout.fillWidth: true
                                text: qsTr("Play sound")
                                checked: studio.notificationSettings.playSound
                                onToggled: studio.setNotificationSetting("playSound", checked)
                            }
                            StudioCheckBox {
                                Layout.fillWidth: true
                                text: qsTr("Keep tracking when hidden")
                                checked: studio.notificationSettings.keepTracking
                                onToggled: studio.setNotificationSetting("keepTracking", checked)
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: preferences.page === "connections"
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("OMARCHY DEFAULT")
                            color: root.muted
                            font.pixelSize: 11
                            font.weight: Font.Bold
                            font.letterSpacing: 0.7
                        }
                        StudioGhostButton {
                            visible: preferences.unconnectedInstallableCount > 0
                            implicitHeight: 22
                            leftPadding: 7
                            rightPadding: 7
                            font.pixelSize: 11
                            font.weight: Font.Medium
                            text: qsTr("Connect all (%1)").arg(preferences.unconnectedInstallableCount)
                            onClicked: studio.connectAllAgents()
                        }
                        StudioGhostButton {
                            implicitHeight: 22
                            leftPadding: 7
                            rightPadding: 7
                            font.pixelSize: 11
                            font.weight: Font.Medium
                            subtle: true
                            text: qsTr("↻ Refresh")
                            onClicked: studio.refreshHooks()
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 62
                        radius: 10
                        color: root.stageColor
                        border.width: 1
                        border.color: studio.omarchyAgentConnected
                                      ? Qt.rgba(0.29, 0.87, 0.50, 0.32)
                                      : root.line

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 14
                            anchors.rightMargin: 12
                            spacing: 10

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Omarchy default agent")
                                    color: root.muted
                                    font.pixelSize: 11
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: studio.omarchyAgent.length > 0
                                          ? studio.omarchyAgentLabel
                                          : qsTr("No default agent set")
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    color: root.ink
                                    font.pixelSize: 15
                                    font.weight: Font.DemiBold
                                }
                            }

                            Rectangle {
                                Layout.alignment: Qt.AlignVCenter
                                implicitWidth: defaultStatusRow.implicitWidth + 16
                                implicitHeight: 24
                                radius: 12
                                color: studio.omarchyAgentConnected ? Qt.rgba(0.13, 0.77, 0.37, 0.16)
                                                                    : Qt.rgba(1, 1, 1, 0.06)
                                Row {
                                    id: defaultStatusRow
                                    anchors.centerIn: parent
                                    spacing: 5
                                    Rectangle {
                                        width: 6
                                        height: 6
                                        radius: 3
                                        anchors.verticalCenter: parent.verticalCenter
                                        color: studio.omarchyAgentConnected ? "#4ade80" : root.muted
                                    }
                                    Label {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: studio.omarchyAgentConnected ? qsTr("Connected") : qsTr("Not connected")
                                        color: studio.omarchyAgentConnected ? "#4ade80" : root.quiet
                                        font.pixelSize: 11
                                        font.weight: Font.DemiBold
                                    }
                                }
                            }

                            StudioButton {
                                Layout.alignment: Qt.AlignVCenter
                                visible: preferences.defaultHook !== null && preferences.defaultHook.installable
                                implicitHeight: 32
                                highlighted: !studio.omarchyAgentConnected
                                text: studio.omarchyAgentConnected ? qsTr("Disconnect") : qsTr("Connect")
                                enabled: preferences.defaultHook !== null && preferences.defaultHook.detected
                                onClicked: {
                                    if (studio.omarchyAgentConnected)
                                        studio.disconnectAgent(studio.omarchyAgent)
                                    else
                                        studio.connectAgent(studio.omarchyAgent)
                                }
                            }
                        }
                    }

                    StudioCheckBox {
                        Layout.fillWidth: true
                        text: qsTr("Watch desktop apps (T3, Hermes…)")
                        checked: studio.notificationSettings.watchDesktopApps
                        onToggled: studio.setNotificationSetting("watchDesktopApps", checked)
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 7

                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Click a CLI agent to connect or disconnect hooks. Agents marked Auto report via desktop notifications.")
                            textFormat: Text.PlainText
                            color: root.muted
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: 7

                            Repeater {
                                model: preferences.detectedHooks

                                delegate: Rectangle {
                                    id: hookChip
                                    required property var modelData
                                    readonly property bool interactive: modelData.installable === true
                                    readonly property bool hovered: interactive && chipArea.containsMouse
                                    width: chipRow.implicitWidth + 20
                                    height: 30
                                    radius: 8
                                    opacity: interactive ? 1.0 : 0.72
                                    color: modelData.installed
                                           ? Qt.rgba(root.accent.r, root.accent.g, root.accent.b, hovered ? 0.22 : 0.14)
                                           : hovered ? Qt.rgba(1, 1, 1, 0.06) : root.stageColor
                                    border.width: 1
                                    border.color: modelData.installed
                                                  ? Qt.rgba(root.accent.r, root.accent.g, root.accent.b, hovered ? 0.85 : 0.55)
                                                  : hovered ? root.quiet : root.line

                                    Row {
                                        id: chipRow
                                        anchors.centerIn: parent
                                        spacing: 6
                                        Rectangle {
                                            width: 7
                                            height: 7
                                            radius: 4
                                            anchors.verticalCenter: parent.verticalCenter
                                            color: modelData.installed ? "#4ade80"
                                                 : hookChip.interactive ? root.muted : Qt.rgba(0.68, 0.73, 0.69, 0.45)
                                        }
                                        Label {
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: modelData.label + (modelData.installed ? " ✓" : "")
                                            textFormat: Text.PlainText
                                            color: modelData.installed ? root.ink : root.quiet
                                            font.pixelSize: 12
                                            font.weight: Font.Medium
                                        }
                                        Label {
                                            visible: !hookChip.interactive
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: qsTr("Auto")
                                            color: root.muted
                                            font.pixelSize: 10
                                            font.weight: Font.Medium
                                        }
                                    }

                                    MouseArea {
                                        id: chipArea
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: hookChip.interactive ? Qt.PointingHandCursor : Qt.ArrowCursor
                                        ToolTip.visible: containsMouse
                                        ToolTip.delay: 350
                                        ToolTip.text: !hookChip.interactive
                                                      ? qsTr("Monitored automatically via desktop notifications")
                                                      : (modelData.installed
                                                         ? qsTr("Connected — click to disconnect")
                                                         : qsTr("Click to connect %1 hooks").arg(modelData.label))
                                        onClicked: {
                                            if (!hookChip.interactive)
                                                return
                                            if (modelData.installed)
                                                studio.disconnectAgent(modelData.id)
                                            else
                                                studio.connectAgent(modelData.id)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: preferences.page === "models"
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        visible: preferences.configurableAgents.length > 0

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 170
                            spacing: 5

                            Label {
                                text: qsTr("Agent")
                                color: root.quiet
                                font.pixelSize: 12
                            }
                            StudioComboBox {
                                id: prefAgentSelect
                                objectName: "preferencesAgentSelect"
                                Layout.fillWidth: true
                                textRole: "label"
                                valueRole: "id"
                                model: preferences.configurableAgents
                                onActivated: function(index) {
                                    const chosen = preferences.configurableAgents[index]
                                    if (chosen) {
                                        preferences.selectedAgentId = chosen.id
                                        preferences.syncModelState(true)
                                    }
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 300
                            spacing: 5

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Label {
                                    text: qsTr("Model")
                                    color: root.quiet
                                    font.pixelSize: 12
                                }
                                Item { Layout.fillWidth: true }
                                Label {
                                    visible: studio.loadingModels
                                    text: qsTr("Loading…")
                                    color: root.muted
                                    font.pixelSize: 11
                                }
                                StudioGhostButton {
                                    objectName: "resetAgentModel"
                                    visible: !studio.loadingModels
                                             && (modelInput.editText.trim().length > 0
                                                 || studio.agentModel(preferences.selectedAgentId).length > 0)
                                    implicitHeight: 18
                                    leftPadding: 5
                                    rightPadding: 5
                                    font.pixelSize: 11
                                    font.weight: Font.Medium
                                    subtle: true
                                    text: qsTr("Reset")
                                    onClicked: {
                                        modelInput.currentIndex = -1
                                        modelInput.editText = ""
                                        studio.setAgentModel(preferences.selectedAgentId, "")
                                    }
                                }
                            }

                            StudioComboBox {
                                id: modelInput
                                objectName: "preferencesModelSelect"
                                Layout.fillWidth: true
                                editable: true
                                model: preferences.modelOptions
                                placeholderText: studio.loadingModels ? qsTr("Loading models…") : qsTr("Agent default")
                                onActivated: function(index) {
                                    const chosen = textAt(index)
                                    editText = chosen
                                    studio.setAgentModel(preferences.selectedAgentId, chosen)
                                }
                                onAccepted: preferences.commitModelEdit()
                                onActiveFocusChanged: {
                                    if (!activeFocus && preferences.visible && preferences.selectedAgentId.length > 0)
                                        preferences.commitModelEdit()
                                }
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: preferences.configurableAgents.length > 0
                        text: studio.loadingModels
                              ? qsTr("Loading available models…")
                              : (studio.agentModel(preferences.selectedAgentId).length > 0
                                 ? qsTr("Saved default for this agent: %1").arg(studio.agentModel(preferences.selectedAgentId))
                                 : qsTr("Using the agent’s default model. Type any model ID or choose from the list."))
                        textFormat: Text.PlainText
                        color: root.muted
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: preferences.configurableAgents.length === 0
                        text: qsTr("No detected agents support model overrides yet.")
                        color: root.quiet
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: preferences.page === "workflows"
                    spacing: 8

                    StudioSectionCard {
                        title: qsTr("BACKGROUND WORK")

                        StudioCheckBox {
                            Layout.fillWidth: true
                            text: qsTr("Track long terminal commands")
                            description: qsTr("Shows a toast and badge when builds or tests finish. Click to jump back.")
                            checked: studio.shellIntegration
                            onToggled: studio.setShellIntegration(checked)
                        }

                        StudioCheckBox {
                            Layout.fillWidth: true
                            text: qsTr("Watch local model setup")
                            checked: studio.notificationSettings.watchLocalModels
                            onToggled: studio.setNotificationSetting("watchLocalModels", checked)
                        }

                        StudioCheckBox {
                            Layout.fillWidth: true
                            text: qsTr("Watch agent account quotas")
                            checked: studio.notificationSettings.watchAgentQuotas
                            onToggled: studio.setNotificationSetting("watchAgentQuotas", checked)
                        }
                    }

                    StudioSectionCard {
                        title: qsTr("QUIET CUES")

                        StudioCheckBox {
                            Layout.fillWidth: true
                            text: qsTr("React to reminders")
                            description: qsTr("Visual pet cue only — does not duplicate Omarchy notifications.")
                            checked: studio.notificationSettings.reactToReminders
                            onToggled: studio.setNotificationSetting("reactToReminders", checked)
                        }

                        StudioCheckBox {
                            Layout.fillWidth: true
                            text: qsTr("Show dictation listening cue")
                            checked: studio.notificationSettings.showDictationCue
                            onToggled: studio.setNotificationSetting("showDictationCue", checked)
                        }
                    }

                    StudioSectionCard {
                        title: qsTr("OMARCHY HOOKS")

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            columnSpacing: 16
                            rowSpacing: 4

                            StudioCheckBox {
                                Layout.fillWidth: true
                                text: qsTr("Post-update finished")
                                checked: studio.omarchyHooks["post-update"] === true
                                onToggled: studio.setOmarchyHook("post-update", checked)
                            }
                            StudioCheckBox {
                                Layout.fillWidth: true
                                text: qsTr("Battery low")
                                checked: studio.omarchyHooks["battery-low"] === true
                                onToggled: studio.setOmarchyHook("battery-low", checked)
                            }
                            StudioCheckBox {
                                Layout.fillWidth: true
                                text: qsTr("Theme changed")
                                checked: studio.omarchyHooks["theme-set"] === true
                                onToggled: studio.setOmarchyHook("theme-set", checked)
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Pet for %1").arg(studio.currentTheme || qsTr("this theme"))
                                color: root.quiet
                                font.pixelSize: 12
                            }
                            StudioComboBox {
                                id: themePet
                                Layout.fillWidth: true
                                readonly property var paths: [""].concat(studio.pets.map(function(p) { return p.path }))
                                model: [qsTr("No theme pet")].concat(studio.pets.map(function(p) { return p.name }))
                                currentIndex: Math.max(0, paths.indexOf(studio.themePet))
                                onActivated: studio.setThemePet(currentIndex === 0 ? "" : paths[currentIndex])
                            }
                        }

                        Label {
                            Layout.fillWidth: true
                            visible: studio.omarchyHooks["theme-set"] !== true
                            text: qsTr("Enable Theme changed above to switch pets automatically.")
                            color: root.muted
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 12
                    visible: preferences.page !== ""
                }
            }
        }

        footer: Item {
            implicitHeight: 58
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 1
                color: root.line
                opacity: 0.75
            }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                anchors.topMargin: 10
                anchors.bottomMargin: 12
                spacing: 10

                StudioGhostButton {
                    visible: preferences.page !== ""
                    text: qsTr("‹ All preferences")
                    onClicked: preferences.showPage("")
                }
                Label {
                    Layout.fillWidth: true
                    visible: studio.status.length > 0 && preferences.visible
                    text: studio.status
                    textFormat: Text.PlainText
                    color: root.quiet
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }
                Item {
                    Layout.fillWidth: true
                    visible: !(studio.status.length > 0 && preferences.visible)
                }
                StudioButton {
                    text: qsTr("Done")
                    highlighted: true
                    onClicked: {
                        preferences.commitModelEdit()
                        preferences.close()
                    }
                }
            }
        }
    }

    Dialog {
        id: deleteDialog
        objectName: "deletePetDialog"
        anchors.centerIn: parent
        width: Math.min(400, root.width - 48)
        leftPadding: 20
        rightPadding: 20
        topPadding: 10
        bottomPadding: 18
        modal: true
        title: qsTr("Delete pet?")
        enter: Transition {}
        exit: Transition {}
        standardButtons: Dialog.NoButton

        background: Rectangle {
            color: root.panel
            border.color: root.line
            radius: 14
        }

        Overlay.modal: Rectangle { color: "#990b100d" }

        header: Item {
            implicitHeight: deleteHeaderRow.implicitHeight + 22
            RowLayout {
                id: deleteHeaderRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.leftMargin: 20
                anchors.rightMargin: 16
                anchors.topMargin: 18
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Delete pet?")
                    color: root.ink
                    font.pixelSize: 19
                    font.weight: Font.DemiBold
                }
                StudioGhostButton {
                    implicitWidth: 28
                    implicitHeight: 28
                    leftPadding: 0
                    rightPadding: 0
                    subtle: true
                    text: "✕"
                    font.pixelSize: 13
                    font.weight: Font.Normal
                    Accessible.name: qsTr("Close")
                    onClicked: deleteDialog.close()
                }
            }
        }

        contentItem: ColumnLayout {
            spacing: 14
            Label {
                Layout.fillWidth: true
                text: qsTr("“%1” will be removed from your library. This can’t be undone.").arg(root.deleteName)
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
                color: root.quiet
            }
            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: root.line
                opacity: 0.6
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: 8
                StudioButton {
                    text: qsTr("Cancel")
                    onClicked: deleteDialog.close()
                }
                StudioButton {
                    objectName: "confirmDeletePet"
                    text: qsTr("Delete")
                    danger: true
                    onClicked: {
                        studio.deletePet(root.deletePath)
                        deleteDialog.close()
                    }
                }
            }
        }
    }

    Dialog {
        id: closePrompt
        anchors.centerIn: parent
        width: Math.min(400, root.width - 48)
        leftPadding: 20
        rightPadding: 20
        topPadding: 10
        bottomPadding: 18
        modal: true
        title: qsTr("Cancel pet generation?")
        enter: Transition {}
        exit: Transition {}
        standardButtons: Dialog.NoButton

        background: Rectangle {
            color: root.panel
            border.color: root.line
            radius: 14
        }

        Overlay.modal: Rectangle { color: "#990b100d" }

        header: Item {
            implicitHeight: closePromptHeader.implicitHeight + 22
            RowLayout {
                id: closePromptHeader
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.leftMargin: 20
                anchors.rightMargin: 16
                anchors.topMargin: 18
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Cancel pet generation?")
                    color: root.ink
                    font.pixelSize: 19
                    font.weight: Font.DemiBold
                }
                StudioGhostButton {
                    implicitWidth: 28
                    implicitHeight: 28
                    leftPadding: 0
                    rightPadding: 0
                    subtle: true
                    text: "✕"
                    font.pixelSize: 13
                    font.weight: Font.Normal
                    Accessible.name: qsTr("Close")
                    onClicked: closePrompt.close()
                }
            }
        }

        contentItem: ColumnLayout {
            spacing: 14
            Label {
                Layout.fillWidth: true
                text: qsTr("A pet is still being generated. Closing now will stop the current run.")
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
                color: root.quiet
            }
            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: root.line
                opacity: 0.6
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: 8
                StudioButton {
                    text: qsTr("Keep generating")
                    onClicked: closePrompt.close()
                }
                StudioButton {
                    text: qsTr("Cancel generation")
                    danger: true
                    onClicked: {
                        closePrompt.close()
                        studio.cancel()
                        closeWhenReady.target = studio
                    }
                }
            }
        }
    }

    Connections {
        id: closeWhenReady
        target: null
        function onBusyChanged() {
            if (!studio.busy)
                root.close()
        }
    }

    Connections {
        target: studio
        function onImportSelectionFinished(imported) {
            if (importDialog.visible)
                importDialog.finish(imported)
        }
    }

    Dialog {
        id: importDialog
        objectName: "importDialog"
        anchors.centerIn: parent
        width: Math.min(480, root.width - 48)
        leftPadding: 20
        rightPadding: 20
        topPadding: 10
        bottomPadding: 18
        modal: true
        title: qsTr("Import a pet")
        enter: Transition {}
        exit: Transition {}
        closePolicy: studio.choosingImport ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: pickFile.forceActiveFocus()
        onClosed: errorMessage.text = ""

        function finish(imported) {
            if (imported) {
                bundlePath.clear()
                manualPath.checked = false
                close()
            } else {
                errorMessage.text = studio.status
            }
        }

        function pick(directory) {
            errorMessage.text = ""
            studio.chooseImport(directory)
        }

        function submit() {
            finish(studio.importBundle(bundlePath.text))
        }

        background: Rectangle {
            color: root.panel
            border.color: root.line
            radius: 14
        }

        Overlay.modal: Rectangle { color: "#990b100d" }

        header: Item {
            implicitHeight: importHeaderRow.implicitHeight + 22
            RowLayout {
                id: importHeaderRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.leftMargin: 20
                anchors.rightMargin: 16
                anchors.topMargin: 18
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Import a pet")
                    color: root.ink
                    font.pixelSize: 19
                    font.weight: Font.DemiBold
                }
                StudioGhostButton {
                    implicitWidth: 28
                    implicitHeight: 28
                    leftPadding: 0
                    rightPadding: 0
                    subtle: true
                    text: "✕"
                    font.pixelSize: 13
                    font.weight: Font.Normal
                    Accessible.name: qsTr("Close")
                    onClicked: importDialog.close()
                }
            }
        }

        contentItem: ColumnLayout {
            spacing: 10
            Label {
                Layout.fillWidth: true
                text: qsTr("Choose a bundle folder, pet.json, ZIP, or PNG/WebP sprite sheet.")
                wrapMode: Text.WordWrap
                color: root.quiet
            }
            RowLayout {
                StudioButton {
                    id: pickFile
                    objectName: "pickImportFile"
                    text: qsTr("Choose file…")
                    highlighted: true
                    enabled: !studio.choosingImport
                    onClicked: importDialog.pick(false)
                }
                StudioButton {
                    objectName: "pickImportFolder"
                    text: qsTr("Choose folder…")
                    enabled: !studio.choosingImport
                    onClicked: importDialog.pick(true)
                }
            }
            StudioCheckBox {
                id: manualPath
                Layout.fillWidth: true
                text: qsTr("Enter a path manually")
                enabled: !studio.choosingImport
                onToggled: if (checked) bundlePath.forceActiveFocus()
            }
            TextField {
                id: bundlePath
                objectName: "bundlePath"
                Layout.fillWidth: true
                visible: manualPath.checked
                enabled: !studio.choosingImport
                placeholderText: qsTr("Bundle or sprite sheet path")
                selectByMouse: true
                onAccepted: if (text.trim().length > 0) importDialog.submit()
            }
            Label {
                id: errorMessage
                Layout.fillWidth: true
                visible: text.length > 0
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: "#ffb2aa"
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.topMargin: 2
                height: 1
                color: root.line
                opacity: 0.6
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: 8
                StudioButton {
                    text: qsTr("Cancel")
                    enabled: !studio.choosingImport
                    onClicked: importDialog.close()
                }
                StudioButton {
                    text: qsTr("Import pet")
                    visible: manualPath.checked
                    highlighted: true
                    enabled: !studio.choosingImport && bundlePath.text.trim().length > 0
                    onClicked: importDialog.submit()
                }
            }
        }
    }

    Dialog {
        id: generateDialog
        objectName: "generateDialog"
        anchors.centerIn: parent
        width: Math.min(540, root.width - 48)
        padding: 20
        topPadding: 14
        modal: true
        closePolicy: studio.choosingReference ? Popup.NoAutoClose : Popup.CloseOnEscape
        enter: Transition {}
        exit: Transition {}

        readonly property var run: studio.generation
        readonly property bool showingRun: run.phase !== ""
        property bool showLog: false
        property string selectedAgentId: ""
        property var modelOptions: []
        readonly property var selectedAgent: {
            if (selectedAgentId.length > 0) {
                const match = studio.agents.find(item => item.id === selectedAgentId)
                if (match)
                    return match
            }
            return agent.currentIndex >= 0 && agent.currentIndex < studio.agents.length
                   ? studio.agents[agent.currentIndex] : null
        }
        readonly property bool selectedAgentSupportsModel: selectedAgent !== null && selectedAgent.supportsModel
        readonly property bool canGenerate: selectedAgent !== null
                                            && (petBrief.text.trim().length > 0 || studio.referenceImage.length > 0)
                                            && !studio.busy && !studio.choosingReference

        function clock(seconds) {
            const minutes = Math.floor(seconds / 60)
            return minutes + ":" + String(seconds % 60).padStart(2, "0")
        }

        function headline(phase) {
            switch (phase) {
            case "starting": return qsTr("Starting %1…").arg(run.agent)
            case "working": return qsTr("%1 is creating your pet").arg(run.agent)
            case "checking": return qsTr("Checking sprite sheet…")
            case "cancelling": return qsTr("Stopping %1…").arg(run.agent)
            case "done": return qsTr("Your pet is ready")
            case "failed": return qsTr("Generation failed")
            case "cancelled": return qsTr("Generation cancelled")
            default: return ""
            }
        }

        function syncAgentAndModels(loadRemote, forceRemote) {
            const list = studio.agents
            if (list.length === 0) {
                selectedAgentId = ""
                agent.currentIndex = -1
                modelOptions = []
                genModelInput.currentIndex = -1
                genModelInput.editText = ""
                return
            }
            let idx = list.findIndex(item => item.id === selectedAgentId)
            if (idx < 0 && studio.omarchyAgent.length > 0)
                idx = list.findIndex(item => item.id === studio.omarchyAgent)
            if (idx < 0)
                idx = 0
            selectedAgentId = list[idx].id
            if (agent.currentIndex !== idx)
                agent.currentIndex = idx

            const chosen = list[idx]
            if (!chosen.supportsModel) {
                modelOptions = []
                genModelInput.currentIndex = -1
                genModelInput.editText = ""
                return
            }
            modelOptions = studio.modelSuggestions(selectedAgentId)
            const saved = studio.agentModel(selectedAgentId)
            const savedIdx = modelOptions.indexOf(saved)
            genModelInput.currentIndex = savedIdx
            if (genModelInput.editText !== saved)
                genModelInput.editText = saved
            if (loadRemote)
                studio.loadModelsForAgent(selectedAgentId, !!forceRemote)
        }

        function commitModelEdit() {
            if (!selectedAgentSupportsModel || selectedAgentId.length === 0)
                return
            const next = genModelInput.editText.trim()
            if (next !== studio.agentModel(selectedAgentId))
                studio.setAgentModel(selectedAgentId, next)
        }

        function startGeneration() {
            if (!canGenerate)
                return
            commitModelEdit()
            showLog = false
            studio.generate(selectedAgentId, petBrief.text, studio.referenceImage,
                            selectedAgentSupportsModel ? genModelInput.editText : "")
        }

        onOpened: {
            if (!showingRun) {
                syncAgentAndModels(true, false)
                petBrief.forceActiveFocus()
            }
        }
        onClosed: {
            studio.clearReferenceImageError()
            if (!studio.busy) {
                showLog = false
                studio.resetGeneration()
            }
        }

        Connections {
            target: studio
            function onAgentsChanged() {
                if (generateDialog.visible && !generateDialog.showingRun)
                    generateDialog.syncAgentAndModels(false, false)
            }
            function onModelSuggestionsChanged(agentId) {
                if (!generateDialog.visible || generateDialog.showingRun || agentId !== generateDialog.selectedAgentId)
                    return
                const typed = genModelInput.editText
                generateDialog.modelOptions = studio.modelSuggestions(agentId)
                const idx = generateDialog.modelOptions.indexOf(typed)
                genModelInput.currentIndex = idx
                if (!genModelInput.activeFocus) {
                    const saved = studio.agentModel(agentId)
                    genModelInput.currentIndex = generateDialog.modelOptions.indexOf(saved)
                    genModelInput.editText = saved
                } else if (genModelInput.editText !== typed) {
                    genModelInput.editText = typed
                }
            }
        }

        background: Rectangle {
            color: root.panel
            border.color: root.line
            radius: 14
        }

        Overlay.modal: Rectangle { color: "#990b100d" }

        header: Item {
            implicitHeight: headerRow.implicitHeight + 22
            RowLayout {
                id: headerRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.leftMargin: 20
                anchors.rightMargin: 16
                anchors.topMargin: 18
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: generateDialog.showingRun ? qsTr("Generation progress") : qsTr("Generate a pet")
                    color: root.ink
                    font.pixelSize: 19
                    font.weight: Font.DemiBold
                }
                StudioGhostButton {
                    visible: !studio.busy
                    enabled: !studio.choosingReference
                    implicitWidth: 28
                    implicitHeight: 28
                    leftPadding: 0
                    rightPadding: 0
                    subtle: true
                    text: "✕"
                    font.pixelSize: 13
                    font.weight: Font.Normal
                    Accessible.name: qsTr("Close")
                    onClicked: generateDialog.close()
                }
            }
        }

        contentItem: ColumnLayout {
            spacing: 0
            ColumnLayout {
                Layout.fillWidth: true
                visible: !generateDialog.showingRun
                spacing: 14

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Label {
                            text: qsTr("Describe your pet")
                            color: root.quiet
                            font.pixelSize: 13
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            visible: studio.referenceImage.length > 0
                            text: qsTr("Optional when a reference image is attached")
                            color: root.muted
                            font.pixelSize: 12
                        }
                    }

                    T.TextArea {
                        id: petBrief
                        objectName: "generationBrief"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 86
                        placeholderText: ""
                        topInset: 0
                        bottomInset: 0
                        leftInset: 0
                        rightInset: 0
                        topPadding: 11
                        bottomPadding: 11
                        leftPadding: 12
                        rightPadding: 12
                        color: root.ink
                        selectionColor: root.accent
                        selectedTextColor: root.accentText
                        font.pixelSize: 14
                        selectByMouse: true
                        wrapMode: TextEdit.Wrap
                        verticalAlignment: TextEdit.AlignTop
                        hoverEnabled: true
                        clip: true

                        Keys.onReturnPressed: function(event) {
                            if (event.modifiers & Qt.ControlModifier) {
                                event.accepted = true
                                generateDialog.startGeneration()
                            } else {
                                event.accepted = false
                            }
                        }

                        Label {
                            anchors.fill: parent
                            anchors.topMargin: 11
                            anchors.bottomMargin: 11
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            visible: petBrief.length === 0
                            text: studio.referenceImage.length > 0
                                  ? qsTr("Optional style or personality notes (e.g., pixel art with a tiny scarf)")
                                  : qsTr("A moss-green robot frog with glowing cheeks")
                            color: root.muted
                            font: petBrief.font
                            wrapMode: Text.WordWrap
                        }

                        background: Rectangle {
                            implicitWidth: 200
                            implicitHeight: 86
                            color: root.stageColor
                            radius: 9
                            border.width: petBrief.activeFocus ? 2 : 1
                            border.color: petBrief.activeFocus ? root.accent
                                        : petBrief.hovered ? root.quiet : root.line
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Rectangle {
                        id: referenceBox
                        Layout.fillWidth: true
                        implicitHeight: 48
                        color: root.stageColor
                        border.color: referenceDrop.containsDrag ? root.accent : root.line
                        border.width: referenceDrop.containsDrag ? 2 : 1
                        radius: 9

                        DropArea {
                            id: referenceDrop
                            anchors.fill: parent
                            onDropped: function(drop) {
                                if (drop.hasUrls && drop.urls.length === 1)
                                    studio.setReferenceImageUrl(drop.urls[0])
                            }
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 8
                            spacing: 10
                            visible: studio.referenceImage.length === 0

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Drop a reference image (PNG, JPEG, WebP, GIF)")
                                color: root.muted
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                            StudioButton {
                                objectName: "pickReferenceImage"
                                implicitHeight: 30
                                leftPadding: 10
                                rightPadding: 10
                                font.pixelSize: 12
                                text: qsTr("Attach image…")
                                enabled: !studio.choosingReference
                                onClicked: studio.chooseReferenceImage()
                            }
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 6
                            spacing: 8
                            visible: studio.referenceImage.length > 0

                            Rectangle {
                                Layout.preferredWidth: 32
                                Layout.preferredHeight: 32
                                color: root.panel
                                border.color: root.line
                                radius: 6
                                clip: true

                                Image {
                                    objectName: "referenceImagePreview"
                                    anchors.fill: parent
                                    anchors.margins: 1
                                    source: studio.referenceImageUrl
                                    fillMode: Image.PreserveAspectFit
                                    asynchronous: true
                                    cache: false
                                    sourceSize.width: 64
                                    sourceSize.height: 64
                                }
                            }
                            Label {
                                objectName: "referenceImageName"
                                Layout.fillWidth: true
                                Layout.minimumWidth: 80
                                text: studio.referenceImageName
                                textFormat: Text.PlainText
                                color: root.ink
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                elide: Text.ElideMiddle
                            }
                            Rectangle {
                                implicitWidth: refBadgeLabel.implicitWidth + 12
                                implicitHeight: 20
                                radius: 5
                                color: root.panel
                                border.color: root.line
                                Label {
                                    id: refBadgeLabel
                                    anchors.centerIn: parent
                                    text: qsTr("Reference")
                                    color: root.quiet
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                }
                            }
                            StudioGhostButton {
                                objectName: "changeReferenceImage"
                                text: qsTr("Change")
                                enabled: !studio.choosingReference
                                onClicked: studio.chooseReferenceImage()
                            }
                            StudioGhostButton {
                                objectName: "clearReferenceImage"
                                implicitWidth: 26
                                implicitHeight: 26
                                leftPadding: 0
                                rightPadding: 0
                                subtle: true
                                danger: true
                                text: "✕"
                                font.pixelSize: 12
                                font.weight: Font.Normal
                                Accessible.name: qsTr("Remove reference image")
                                enabled: !studio.choosingReference
                                onClicked: studio.clearReferenceImage()
                            }
                        }
                    }

                    Label {
                        objectName: "referenceImageError"
                        Layout.fillWidth: true
                        visible: studio.referenceImageError.length > 0
                        text: studio.referenceImageError
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font.pixelSize: 12
                        color: "#ffb2aa"
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: root.line
                    opacity: 0.65
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Label {
                            text: qsTr("GENERATION ENGINE")
                            color: root.muted
                            font.pixelSize: 11
                            font.weight: Font.Bold
                            font.letterSpacing: 0.9
                        }
                        Item { Layout.fillWidth: true }
                        StudioGhostButton {
                            objectName: "refreshAgentsButton"
                            implicitHeight: 24
                            leftPadding: 6
                            rightPadding: 6
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            text: qsTr("↻ Refresh")
                            Accessible.name: qsTr("Detect installed agents again")
                            onClicked: {
                                studio.refreshAgents()
                                generateDialog.syncAgentAndModels(true, true)
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.preferredWidth: generateDialog.selectedAgentSupportsModel ? 180 : 1
                            spacing: 5

                            Label {
                                text: qsTr("Agent")
                                color: root.quiet
                                font.pixelSize: 12
                            }
                            StudioComboBox {
                                id: agent
                                objectName: "generationAgentSelect"
                                Layout.fillWidth: true
                                textRole: "label"
                                valueRole: "id"
                                model: studio.agents
                                enabled: count > 0
                                displayText: count > 0 ? currentText : qsTr("No agents detected")
                                onActivated: function(index) {
                                    const chosen = studio.agents[index]
                                    if (chosen) {
                                        generateDialog.selectedAgentId = chosen.id
                                        generateDialog.syncAgentAndModels(true, false)
                                    }
                                }
                            }
                        }

                        ColumnLayout {
                            visible: generateDialog.selectedAgentSupportsModel
                            Layout.fillWidth: true
                            Layout.preferredWidth: 310
                            spacing: 5

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Label {
                                    text: qsTr("Model")
                                    color: root.quiet
                                    font.pixelSize: 12
                                }
                                Item { Layout.fillWidth: true }
                                Label {
                                    visible: studio.loadingModels
                                    text: qsTr("Loading…")
                                    color: root.muted
                                    font.pixelSize: 11
                                }
                                StudioGhostButton {
                                    objectName: "resetGenerationModel"
                                    visible: !studio.loadingModels
                                             && (genModelInput.editText.trim().length > 0
                                                 || studio.agentModel(generateDialog.selectedAgentId).length > 0)
                                    implicitHeight: 18
                                    leftPadding: 5
                                    rightPadding: 5
                                    font.pixelSize: 11
                                    font.weight: Font.Medium
                                    subtle: true
                                    text: qsTr("Reset")
                                    onClicked: {
                                        genModelInput.currentIndex = -1
                                        genModelInput.editText = ""
                                        studio.setAgentModel(generateDialog.selectedAgentId, "")
                                    }
                                }
                            }

                            StudioComboBox {
                                id: genModelInput
                                objectName: "generationModelSelect"
                                Layout.fillWidth: true
                                editable: true
                                model: generateDialog.modelOptions
                                placeholderText: studio.loadingModels ? qsTr("Loading models…") : qsTr("Agent default")
                                onActivated: function(index) {
                                    const chosen = textAt(index)
                                    editText = chosen
                                    studio.setAgentModel(generateDialog.selectedAgentId, chosen)
                                }
                                onAccepted: generateDialog.commitModelEdit()
                                onActiveFocusChanged: {
                                    if (!activeFocus && generateDialog.visible && !generateDialog.showingRun)
                                        generateDialog.commitModelEdit()
                                }
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: agent.count === 0
                        text: qsTr("Install a supported agent CLI or configure a custom agent, then refresh.")
                        wrapMode: Text.WordWrap
                        font.pixelSize: 12
                        color: root.quiet
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    spacing: 8

                    StudioGhostButton {
                        objectName: "changeModelInPreferences"
                        subtle: true
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        text: qsTr("Preferences…")
                        onClicked: preferences.openForAgent(generateDialog.selectedAgentId)
                    }
                    Item { Layout.fillWidth: true }
                    StudioButton {
                        text: qsTr("Cancel")
                        enabled: !studio.choosingReference
                        onClicked: generateDialog.close()
                    }
                    StudioButton {
                        objectName: "startGeneration"
                        text: qsTr("Generate pet")
                        highlighted: true
                        enabled: generateDialog.canGenerate
                        onClicked: generateDialog.startGeneration()
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                visible: generateDialog.showingRun
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        objectName: "generationHeadline"
                        Layout.fillWidth: true
                        text: generateDialog.headline(generateDialog.run.phase)
                        textFormat: Text.PlainText
                        color: root.ink
                        font.pixelSize: 17
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        text: qsTr("Elapsed %1").arg(generateDialog.clock(generateDialog.run.elapsed))
                        color: root.quiet
                        font.family: "monospace"
                    }
                }

                ProgressBar {
                    Layout.fillWidth: true
                    visible: studio.busy || generateDialog.run.phase === "done"
                    indeterminate: studio.busy
                    value: generateDialog.run.phase === "done" ? 1 : 0
                }

                Label {
                    Layout.fillWidth: true
                    visible: studio.busy && generateDialog.run.phase === "working"
                    text: generateDialog.run.quiet < 30
                          ? qsTr("Last activity %1 ago").arg(generateDialog.clock(generateDialog.run.quiet))
                          : qsTr("Still running · last activity %1 ago").arg(generateDialog.clock(generateDialog.run.quiet))
                    color: root.quiet
                }

                Label {
                    Layout.fillWidth: true
                    visible: (generateDialog.run.model || "").length > 0
                    text: qsTr("Model · %1").arg(generateDialog.run.model || "")
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    color: root.quiet
                }

                Label {
                    Layout.fillWidth: true
                    visible: (generateDialog.run.reference || "").length > 0
                    text: qsTr("Reference · %1").arg(generateDialog.run.reference || "")
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    color: root.quiet
                }

                Repeater {
                    model: [
                        { label: qsTr("Manifest · pet.json"), ready: generateDialog.run.manifest },
                        { label: qsTr("Sprite sheet · PNG or WebP"), ready: generateDialog.run.sheet }
                    ]
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        Label {
                            text: modelData.ready ? "✓" : "○"
                            color: modelData.ready ? root.accent : root.quiet
                        }
                        Label {
                            Layout.fillWidth: true
                            text: modelData.label
                            color: root.ink
                        }
                        Label {
                            text: modelData.ready ? qsTr("Found") : qsTr("Pending")
                            color: modelData.ready ? root.accent : root.quiet
                        }
                    }
                }

                Label {
                    Layout.fillWidth: true
                    visible: generateDialog.run.message !== ""
                    text: generateDialog.run.message
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    maximumLineCount: 4
                    elide: Text.ElideRight
                    color: generateDialog.run.phase === "failed" ? "#ffb2aa" : root.ink
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.min(138, root.height * 0.24)
                    visible: generateDialog.showLog
                    color: root.stageColor
                    border.color: root.line
                    radius: 6

                    Flickable {
                        id: logScroll
                        anchors.fill: parent
                        anchors.margins: 9
                        contentWidth: width
                        contentHeight: outputText.contentHeight
                        boundsBehavior: Flickable.StopAtBounds
                        clip: true

                        property bool followTail: true
                        function scrollToTail() {
                            if (followTail)
                                contentY = Math.max(0, contentHeight - height)
                        }
                        onMovementEnded: followTail = atYEnd
                        onContentHeightChanged: Qt.callLater(scrollToTail)
                        onVisibleChanged: if (visible) {
                            followTail = true
                            Qt.callLater(scrollToTail)
                        }

                        TextEdit {
                            id: outputText
                            width: logScroll.width - 8
                            readOnly: true
                            selectByMouse: true
                            textFormat: TextEdit.PlainText
                            wrapMode: TextEdit.Wrap
                            font.family: "monospace"
                            font.pixelSize: 11
                            color: root.quiet
                            text: generateDialog.run.log || qsTr("The agent hasn’t printed any output yet.")
                        }

                        ScrollBar.vertical: ScrollBar {}
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: 2
                    height: 1
                    color: root.line
                    opacity: 0.6
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    StudioGhostButton {
                        objectName: "toggleGenerationLog"
                        text: generateDialog.showLog ? qsTr("Hide agent output") : qsTr("View agent output")
                        onClicked: generateDialog.showLog = !generateDialog.showLog
                    }
                    Item { Layout.fillWidth: true }
                    StudioButton {
                        visible: studio.busy
                        text: qsTr("Hide progress")
                        onClicked: generateDialog.close()
                    }
                    StudioButton {
                        objectName: "cancelGeneration"
                        visible: studio.busy
                        danger: true
                        enabled: generateDialog.run.phase !== "cancelling" && generateDialog.run.phase !== "checking"
                        text: qsTr("Cancel generation")
                        onClicked: studio.cancel()
                    }
                    StudioButton {
                        visible: !studio.busy && generateDialog.run.phase !== "done"
                        text: qsTr("Edit brief")
                        onClicked: {
                            generateDialog.showLog = false
                            studio.resetGeneration()
                            studio.refreshAgents()
                            petBrief.forceActiveFocus()
                        }
                    }
                    StudioButton {
                        visible: !studio.busy
                        highlighted: generateDialog.run.phase === "done"
                        text: generateDialog.run.phase === "done" ? qsTr("Preview pet") : qsTr("Close")
                        onClicked: generateDialog.close()
                    }
                }
            }
        }
    }

    header: Rectangle {
        implicitHeight: 60
        color: root.color

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 22
            anchors.rightMargin: 22
            spacing: 10

            Image {
                Layout.preferredWidth: 32
                Layout.preferredHeight: 32
                source: "qrc:/icon.png"
                fillMode: Image.PreserveAspectFit
                mipmap: true
            }
            Label {
                text: qsTr("Omarchy Pet Studio")
                color: root.ink
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }
            Rectangle {
                Layout.leftMargin: 4
                implicitWidth: statusPillRow.implicitWidth + 16
                implicitHeight: 24
                radius: 12
                color: studio.overlayVisible
                       ? Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.14)
                       : root.panel
                border.width: 1
                border.color: studio.overlayVisible
                              ? Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.45)
                              : root.line

                Row {
                    id: statusPillRow
                    anchors.centerIn: parent
                    spacing: 6
                    Rectangle {
                        width: 7
                        height: 7
                        radius: 4
                        anchors.verticalCenter: parent.verticalCenter
                        color: studio.overlayVisible ? root.accent : root.muted
                    }
                    Label {
                        objectName: "desktopStatus"
                        anchors.verticalCenter: parent.verticalCenter
                        text: studio.overlayVisible ? qsTr("On desktop") : qsTr("Desktop hidden")
                        color: studio.overlayVisible ? root.ink : root.quiet
                        font.pixelSize: 11
                        font.weight: Font.Medium
                    }
                }
            }
            Item { Layout.fillWidth: true }
            StudioButton {
                objectName: "importButton"
                text: qsTr("Import")
                onClicked: root.openImport()
            }
            StudioButton {
                objectName: "generateButton"
                text: studio.generation.phase !== "" ? qsTr("Generation progress") : qsTr("Generate")
                highlighted: true
                onClicked: root.openGenerator()
            }
            StudioButton {
                objectName: "preferencesButton"
                text: qsTr("Preferences")
                onClicked: preferences.openPage("")
            }
        }

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: root.line
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            Rectangle {
                Layout.preferredWidth: 228
                Layout.minimumWidth: 188
                Layout.fillHeight: true
                color: root.panel
                border.color: root.line
                radius: 11

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 11
                    spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("My pets")
                            color: root.ink
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                        }
                        Rectangle {
                            implicitWidth: Math.max(20, libraryCountLabel.implicitWidth + 10)
                            implicitHeight: 18
                            radius: 9
                            color: root.stageColor
                            border.width: 1
                            border.color: root.line
                            Label {
                                id: libraryCountLabel
                                anchors.centerIn: parent
                                text: library.count.toLocaleString(Qt.locale(), 'f', 0)
                                color: root.quiet
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                            }
                        }
                        StudioGhostButton {
                            implicitWidth: 26
                            implicitHeight: 26
                            leftPadding: 0
                            rightPadding: 0
                            subtle: true
                            text: "↻"
                            font.pixelSize: 14
                            font.weight: Font.Medium
                            Accessible.name: qsTr("Refresh pet library")
                            ToolTip.visible: hovered
                            ToolTip.text: Accessible.name
                            onClicked: studio.refresh()
                        }
                    }

                    ListView {
                        id: library
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        model: studio.pets
                        clip: true
                        spacing: 4
                        ScrollBar.vertical: ScrollBar {}

                        delegate: ItemDelegate {
                            id: petRow
                            required property var modelData
                            width: ListView.view.width
                            height: 58
                            highlighted: studio.active === modelData.path
                            padding: 7
                            Accessible.name: modelData.name
                            Accessible.description: subtitle.text
                            onClicked: studio.select(modelData.path, modelData.external)

                            background: Rectangle {
                                radius: 7
                                color: petRow.highlighted ? Qt.tint(root.panel, Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.13))
                                                          : petRow.hovered ? root.stageColor : "transparent"
                                border.color: petRow.highlighted || petRow.activeFocus ? root.accent : "transparent"
                            }

                            contentItem: RowLayout {
                                spacing: 8
                                Rectangle {
                                    Layout.preferredWidth: 40
                                    Layout.preferredHeight: 40
                                    color: root.stageColor
                                    radius: 6
                                    PetSprite {
                                        anchors.fill: parent
                                        anchors.margins: 3
                                        bundle: petRow.modelData.path
                                        reducedMotion: true
                                    }
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Label {
                                        Layout.fillWidth: true
                                        text: petRow.modelData.name
                                        textFormat: Text.PlainText
                                        font.weight: Font.DemiBold
                                        color: root.ink
                                        elide: Text.ElideRight
                                    }
                                    Label {
                                        id: subtitle
                                        Layout.fillWidth: true
                                        text: petRow.modelData.external ? qsTr("Import from Codex") : qsTr("Local library")
                                        font.pixelSize: 11
                                        color: root.quiet
                                        elide: Text.ElideRight
                                    }
                                }
                                ToolButton {
                                    id: deleteButton
                                    objectName: "deletePetButton"
                                    visible: !petRow.modelData.external
                                    Layout.alignment: Qt.AlignVCenter
                                    implicitWidth: 26
                                    implicitHeight: 26
                                    padding: 0
                                    text: "✕"
                                    font.pixelSize: 12
                                    Accessible.name: qsTr("Delete %1").arg(petRow.modelData.name)
                                    ToolTip.visible: hovered
                                    ToolTip.text: Accessible.name
                                    contentItem: Label {
                                        text: deleteButton.text
                                        font: deleteButton.font
                                        color: deleteButton.hovered ? "#ffb2aa" : root.quiet
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                    background: Rectangle {
                                        radius: 5
                                        color: deleteButton.hovered ? Qt.rgba(1, 0.35, 0.3, 0.12) : "transparent"
                                        border.color: deleteButton.visualFocus ? root.ink : "transparent"
                                    }
                                    onClicked: {
                                        root.deletePath = petRow.modelData.path
                                        root.deleteName = petRow.modelData.name
                                        deleteDialog.open()
                                    }
                                }
                            }
                        }

                        Label {
                            anchors.centerIn: parent
                            width: parent.width - 18
                            visible: library.count === 0
                            text: qsTr("Import or generate your first pet.")
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            color: root.quiet
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: root.panel
                border.color: root.line
                radius: 11

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 1
                    spacing: 0

                    Item {
                        id: stage
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 180
                        clip: true

                        Rectangle {
                            anchors.fill: parent
                            color: root.stageColor
                            topLeftRadius: 10
                            topRightRadius: 10
                        }
                        Canvas {
                            anchors.fill: parent
                            anchors.margins: 7
                            onWidthChanged: requestPaint()
                            onHeightChanged: requestPaint()
                            onPaint: {
                                const ctx = getContext("2d")
                                ctx.clearRect(0, 0, width, height)
                                ctx.fillStyle = "#39483e"
                                for (let y = 9; y < height; y += 17)
                                    for (let x = 9; x < width; x += 17)
                                        ctx.fillRect(x, y, 1, 1)
                            }
                        }
                        Rectangle {
                            anchors.centerIn: parent
                            width: Math.min(parent.width - 34, 285)
                            height: Math.min(parent.height - 35, 270)
                            radius: width / 2
                            color: Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.04)
                        }
                        PetSprite {
                            anchors.centerIn: parent
                            width: height * 192 / 208
                            height: Math.min(stage.height - 50, stage.width - 34, 270)
                            bundle: studio.active
                            animation: states.currentValue || ""
                            reducedMotion: studio.reducedMotion
                        }
                        RowLayout {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 12
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Animation preview")
                                color: root.quiet
                                font.family: "monospace"
                                font.pixelSize: 11
                            }
                            Label {
                                visible: studio.active.length > 0
                                color: root.ink
                                text: states.currentText
                                font.pixelSize: 11
                                font.weight: Font.Medium
                                leftPadding: 10
                                rightPadding: 10
                                topPadding: 4
                                bottomPadding: 4
                                background: Rectangle {
                                    color: root.panel
                                    border.color: root.line
                                    radius: 6
                                }
                            }
                        }
                        ColumnLayout {
                            anchors.centerIn: parent
                            width: Math.min(parent.width - 48, 410)
                            visible: studio.active.length === 0
                            spacing: 6
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Drop a pet bundle or sprite sheet here")
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.WordWrap
                                color: root.ink
                                font.pixelSize: 14
                                font.weight: Font.DemiBold
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Supports .codex-pet folders, ZIP archives, and PNG/WebP sprite sheets")
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.WordWrap
                                color: root.muted
                                font.pixelSize: 12
                            }
                        }
                        DropArea {
                            id: importDrop
                            anchors.fill: parent
                            onDropped: function(drop) {
                                if (drop.hasUrls && drop.urls.length === 1)
                                    studio.importUrl(drop.urls[0])
                            }
                        }
                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: 3
                            visible: importDrop.containsDrag
                            color: "transparent"
                            border.color: root.accent
                            border.width: 2
                            radius: 8
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.margins: 12
                        spacing: 6
                        RowLayout {
                            Layout.fillWidth: true
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label {
                                    Layout.fillWidth: true
                                    text: root.activePet?.name ?? qsTr("No pet selected")
                                    textFormat: Text.PlainText
                                    color: root.ink
                                    font.pixelSize: 16
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                }
                                Label {
                                    visible: root.activePet !== null
                                    text: root.activePet && root.activePet.external
                                          ? qsTr("Codex library") : qsTr("Local library")
                                    color: root.quiet
                                    font.pixelSize: 11
                                }
                            }
                            StudioButton {
                                objectName: "desktopToggle"
                                text: studio.overlayVisible ? qsTr("Hide pet") : qsTr("Show on desktop")
                                highlighted: true
                                enabled: studio.overlayVisible || studio.active.length > 0
                                onClicked: studio.overlayVisible ? studio.hidePet() : studio.showPet()
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Test an animation")
                                color: root.quiet
                                opacity: studio.active.length > 0 ? 1 : 0.45
                            }
                            StudioComboBox {
                                id: states
                                objectName: "motionSelect"
                                Layout.preferredWidth: 152
                                enabled: studio.active.length > 0
                                Accessible.name: qsTr("Animation preview")
                                textRole: "label"
                                valueRole: "state"
                                model: [
                                    { label: qsTr("Idle"), state: "" },
                                    { label: qsTr("Wave"), state: "waving" },
                                    { label: qsTr("Jump"), state: "jumping" },
                                    { label: qsTr("Working"), state: "running" },
                                    { label: qsTr("Waiting"), state: "waiting" },
                                    { label: qsTr("Review"), state: "review" },
                                    { label: qsTr("Failed"), state: "failed" },
                                    { label: qsTr("Run left"), state: "running-left" },
                                    { label: qsTr("Run right"), state: "running-right" }
                                ]
                            }
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: studio.busy || statusLabel.text.length > 0
            BusyIndicator {
                Layout.preferredWidth: 24
                Layout.preferredHeight: 24
                visible: running
                running: studio.busy
            }
            Label {
                id: statusLabel
                Layout.fillWidth: true
                text: studio.status
                textFormat: Text.PlainText
                color: root.quiet
                elide: Text.ElideRight
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.NoButton
                    ToolTip.visible: containsMouse && statusLabel.truncated
                    ToolTip.text: statusLabel.text
                }
            }
        }
    }
}
