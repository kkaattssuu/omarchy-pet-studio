import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import PetStudio

ApplicationWindow {
    id: root
    property bool showPreferencesOnOpen: false
    Component.onCompleted: {
        studio.trackOverlay()
        if (showPreferencesOnOpen)
            preferences.open()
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
    readonly property color line: "#37413b"
    readonly property color panel: "#202923"
    readonly property color stageColor: "#171e1a"
    readonly property var activePet: studio.pets.find(pet => pet.path === studio.active) || null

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

        contentItem: Label {
            text: control.text
            textFormat: Text.PlainText
            font: control.font
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: control.highlighted && control.enabled ? root.accentText : root.ink
            opacity: control.enabled ? 1 : 0.48
        }
        background: Rectangle {
            implicitWidth: 58
            implicitHeight: 36
            radius: 7
            color: control.highlighted && control.enabled
                   ? (control.down ? Qt.darker(root.accent, 1.16) : control.hovered ? Qt.lighter(root.accent, 1.08) : root.accent)
                   : control.hovered && control.enabled ? root.panel : "transparent"
            border.color: control.visualFocus ? root.ink : control.highlighted && control.enabled ? root.accent : root.line
        }
    }

    Shortcut {
        sequence: "Ctrl+Q"
        context: Qt.ApplicationShortcut
        onActivated: root.close()
    }

    Shortcut { sequence: "Ctrl+I"; onActivated: root.openImport() }
    Shortcut { sequence: "Ctrl+N"; onActivated: root.openGenerator() }
    Shortcut { sequence: "Ctrl+,"; onActivated: preferences.open() }

    onClosing: function(event) {
        if (studio.busy) {
            event.accepted = false
            closePrompt.open()
        }
    }

    Dialog {
        id: preferences
        anchors.centerIn: parent
        modal: true
        title: qsTr("Desktop pet preferences")
        standardButtons: Dialog.Close

        ColumnLayout {
            Label { text: qsTr("Pet size") }
            RowLayout {
                Slider {
                    id: petSize
                    from: 72
                    to: 240
                    stepSize: 6
                    value: studio.petWidth
                    onMoved: studio.setPreferences(value, studio.reducedMotion)
                }
                Label { text: qsTr("%1 px").arg(studio.petWidth) }
                Button {
                    text: qsTr("Reset size")
                    onClicked: {
                        studio.setPreferences(144, studio.reducedMotion)
                        petSize.value = studio.petWidth
                    }
                }
            }
            Label { text: qsTr("Screen position") }
            Label { text: qsTr("Drag the pet to move it anywhere on the screen.") }
            RowLayout {
                ComboBox {
                    id: corner
                    Layout.fillWidth: true
                    model: [qsTr("Top left"), qsTr("Top right"), qsTr("Bottom left"), qsTr("Bottom right")]
                    currentIndex: studio.petCorner
                    onActivated: studio.placeInCorner(currentIndex)
                }
                Button {
                    text: qsTr("Move to corner")
                    onClicked: studio.placeInCorner(corner.currentIndex)
                }
            }
            CheckBox {
                text: qsTr("Reduce pet motion")
                checked: studio.reducedMotion
                onToggled: studio.setPreferences(studio.petWidth, checked)
            }
        }
    }

    Dialog {
        id: closePrompt
        anchors.centerIn: parent
        modal: true
        title: qsTr("Cancel pet generation?")
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: {
            studio.cancel()
            closeWhenReady.target = studio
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
            CheckBox {
                id: manualPath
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
            RowLayout {
                Layout.alignment: Qt.AlignRight
                Button {
                    text: qsTr("Cancel")
                    enabled: !studio.choosingImport
                    onClicked: importDialog.close()
                }
                Button {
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
        width: Math.min(510, root.width - 48)
        padding: 18
        modal: true
        closePolicy: Popup.CloseOnEscape
        enter: Transition {}
        exit: Transition {}

        readonly property var run: studio.generation
        readonly property bool showingRun: run.phase !== ""
        property bool showLog: false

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

        onOpened: if (!showingRun) petBrief.forceActiveFocus()
        onClosed: if (!studio.busy) {
            showLog = false
            studio.resetGeneration()
        }

        background: Rectangle {
            color: root.panel
            border.color: root.line
            radius: 13
        }

        Overlay.modal: Rectangle { color: "#990b100d" }

        header: Label {
            padding: 18
            bottomPadding: 1
            text: generateDialog.showingRun ? qsTr("Generation progress") : qsTr("Generate a pet")
            color: root.ink
            font.pixelSize: 19
            font.weight: Font.DemiBold
        }

        contentItem: ColumnLayout {
            spacing: 0
            ColumnLayout {
                Layout.fillWidth: true
                visible: !generateDialog.showingRun
                spacing: 10
                Label { text: qsTr("Describe your pet"); color: root.quiet }
                TextArea {
                    id: petBrief
                    objectName: "generationBrief"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 90
                    placeholderText: qsTr("A moss-green robot frog with glowing cheeks")
                    selectByMouse: true
                    wrapMode: TextEdit.Wrap
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Agent"); color: root.quiet }
                    ComboBox {
                        id: agent
                        objectName: "generationAgentSelect"
                        Layout.fillWidth: true
                        textRole: "label"
                        valueRole: "id"
                        model: studio.agents
                        enabled: count > 0
                        displayText: count > 0 ? currentText : qsTr("No agents detected")
                    }
                    StudioButton {
                        text: qsTr("Refresh")
                        Accessible.name: qsTr("Detect installed agents again")
                        onClicked: {
                            const before = agent.currentValue
                            studio.refreshAgents()
                            const index = agent.indexOfValue(before)
                            if (index >= 0)
                                agent.currentIndex = index
                        }
                    }
                }
                Label {
                    Layout.fillWidth: true
                    visible: agent.count === 0
                    text: qsTr("Install a supported agent CLI or configure a custom agent, then refresh.")
                    wrapMode: Text.WordWrap
                    color: root.quiet
                }
                RowLayout {
                    Layout.alignment: Qt.AlignRight
                    StudioButton { text: qsTr("Cancel"); onClicked: generateDialog.close() }
                    StudioButton {
                        objectName: "startGeneration"
                        text: qsTr("Generate pet")
                        highlighted: true
                        enabled: agent.currentIndex >= 0 && petBrief.text.trim().length > 0 && !studio.busy
                        onClicked: {
                            generateDialog.showLog = false
                            studio.generate(agent.currentValue, petBrief.text)
                        }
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

                StudioButton {
                    objectName: "toggleGenerationLog"
                    Layout.alignment: Qt.AlignLeft
                    text: generateDialog.showLog ? qsTr("Hide agent output") : qsTr("View agent output")
                    onClicked: generateDialog.showLog = !generateDialog.showLog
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

                RowLayout {
                    Layout.alignment: Qt.AlignRight
                    StudioButton {
                        visible: studio.busy
                        text: qsTr("Hide progress")
                        onClicked: generateDialog.close()
                    }
                    StudioButton {
                        objectName: "cancelGeneration"
                        visible: studio.busy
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
        implicitHeight: 62
        color: root.color

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 22
            anchors.rightMargin: 22
            spacing: 9

            Image {
                Layout.preferredWidth: 34
                Layout.preferredHeight: 34
                source: "qrc:/icon.png"
                fillMode: Image.PreserveAspectFit
                mipmap: true
            }
            Label {
                Layout.fillWidth: true
                text: qsTr("Omarchy Pet Studio")
                color: root.ink
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }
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
                onClicked: preferences.open()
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
        anchors.margins: 22
        spacing: 13

        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("Pet Studio")
                color: root.ink
                font.pixelSize: 31
                font.weight: Font.DemiBold
            }
            Rectangle {
                width: 7
                height: 7
                radius: 4
                color: studio.overlayVisible ? root.accent : root.quiet
            }
            Label {
                objectName: "desktopStatus"
                text: studio.overlayVisible ? qsTr("On desktop") : qsTr("Desktop hidden")
                color: root.quiet
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            Rectangle {
                Layout.preferredWidth: 225
                Layout.minimumWidth: 184
                Layout.fillHeight: true
                color: root.panel
                border.color: root.line
                radius: 11

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 11
                    spacing: 5
                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("My pets")
                            color: root.ink
                            font.weight: Font.DemiBold
                        }
                        Label { text: library.count.toLocaleString(Qt.locale(), 'f', 0); color: root.quiet }
                        ToolButton {
                            text: "↻"
                            font.pixelSize: 20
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
                                padding: 5
                                background: Rectangle { color: root.panel; radius: 5 }
                            }
                        }
                        Label {
                            anchors.centerIn: parent
                            width: parent.width - 32
                            visible: studio.active.length === 0
                            text: qsTr("Drop a pet bundle or sprite sheet here")
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            color: root.ink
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
                                    text: qsTr("Local library")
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
                            }
                            ComboBox {
                                id: states
                                objectName: "motionSelect"
                                Layout.preferredWidth: 135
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
