import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: binds
    readonly property bool active: recorder.visible
    readonly property var shortcuts: [...backend.keybinds].sort((a, b) => a.presetId.localeCompare(b.presetId))
    readonly property bool needsRegistration: shortcuts.some(binding => binding.desktop && !binding.desktopActive)

    ColumnLayout {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: Math.min(parent.width, 760)
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Heading { text: qsTr("Your shortcuts"); Layout.fillWidth: true }
            AimButton {
                objectName: "addShortcut"
                primary: true
                enabled: backend.presets.length > 0
                text: qsTr("Add shortcut")
                onClicked: recorder.start("", "", "", false)
            }
        }

        Caption {
            visible: binds.shortcuts.length === 0
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: qsTr("Add a shortcut to switch to a crosshair with a key or mouse button.")
        }

        RowLayout {
            visible: binds.needsRegistration
            Layout.fillWidth: true
            Caption {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: backend.shortcutStatus
            }
            AimButton {
                text: qsTr("Register desktop shortcuts")
                onClicked: backend.registerDesktopShortcuts()
            }
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            model: binds.shortcuts
            ScrollBar.vertical: ScrollBar {}
            delegate: Surface {
                id: entry
                required property var modelData
                readonly property string designName: backend.presets.find(preset => preset.id === modelData.presetId)?.name ?? ""
                width: ListView.view.width - 10
                height: shortcutRow.implicitHeight + 18
                border.color: backend.activeId === modelData.presetId ? paletteUi.accent : paletteUi.line
                RowLayout {
                    id: shortcutRow
                    anchors.fill: parent
                    anchors.margins: 9
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Heading {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: entry.designName
                            font.pixelSize: 14
                        }
                        Caption {
                            text: entry.modelData.desktopActive ? qsTr("Desktop-wide") : qsTr("In Crosshairs only")
                        }
                    }
                    AimButton {
                        objectName: "recordShortcut-" + entry.modelData.id
                        implicitHeight: 34
                        text: entry.modelData.trigger || entry.modelData.sequence
                        Accessible.description: qsTr("Edit shortcut")
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Edit shortcut")
                        onClicked: recorder.start(entry.modelData.id, entry.modelData.presetId,
                                                  entry.designName, entry.modelData.desktop)
                    }
                }
            }
        }
    }

    Dialog {
        id: recorder
        objectName: "shortcutRecorder"
        property string editingId
        property string existingPresetId
        property string designName
        readonly property string presetId: existingPresetId || (design.currentValue ?? "")
        readonly property var binding: binds.shortcuts.find(entry => entry.id === editingId)
        title: editingId ? qsTr("Shortcut for %1").arg(designName) : qsTr("Add shortcut")
        modal: true
        focus: true
        standardButtons: editingId ? Dialog.Save | Dialog.Cancel : Dialog.Cancel
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(430, parent.width - 24)
        closePolicy: Popup.NoAutoClose
        background: Surface {}
        function start(id, preset, name, desktop) {
            backend.clearNotice()
            editingId = id
            existingPresetId = preset
            designName = name
            design.currentIndex = -1
            global.checked = desktop
            capture.modifierCandidate = 0
            open()
        }
        onOpened: {
            if (editingId)
                capture.forceActiveFocus()
            else
                design.forceActiveFocus()
        }
        onAccepted: {
            if (editingId)
                backend.setKeybindDesktop(editingId, global.checked)
        }
        contentItem: ColumnLayout {
            ComboBox {
                id: design
                objectName: "shortcutDesign"
                visible: !recorder.editingId
                Layout.fillWidth: true
                model: backend.presets
                textRole: "name"
                valueRole: "id"
                displayText: currentIndex < 0 ? qsTr("Choose a crosshair") : currentText
                Accessible.name: qsTr("Choose a crosshair")
                onActivated: capture.forceActiveFocus()
            }
            CheckBox {
                id: global
                visible: recorder.presetId !== ""
                text: qsTr("Works in other windows")
                onToggled: capture.forceActiveFocus()
            }
            Surface {
                visible: recorder.presetId !== ""
                Layout.fillWidth: true
                implicitHeight: 58
                color: paletteUi.tint
                border.color: paletteUi.accent
                Item {
                    id: capture
                    objectName: "shortcutCapture"
                    anchors.fill: parent
                    activeFocusOnTab: true
                    property int modifierCandidate: 0
                    Caption {
                        anchors.fill: parent
                        anchors.margins: 8
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        wrapMode: Text.Wrap
                        text: qsTr("Press a key or click a mouse button here")
                    }
                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.AllButtons
                        onPressed: mouse => {
                            capture.modifierCandidate = 0
                            if (backend.recordMousebind(recorder.presetId, mouse.button, mouse.modifiers,
                                                        global.checked, recorder.editingId))
                                recorder.close()
                        }
                    }
                    Keys.onPressed: event => {
                        event.accepted = true
                        if (event.isAutoRepeat)
                            return
                        if ([Qt.Key_Control, Qt.Key_Alt, Qt.Key_Shift, Qt.Key_Meta, Qt.Key_AltGr].includes(event.key)) {
                            capture.modifierCandidate = event.key
                            return
                        }
                        capture.modifierCandidate = 0
                        if (backend.recordKeybind(recorder.presetId, event.key, event.modifiers, global.checked,
                                                   event.nativeScanCode, recorder.editingId))
                            recorder.close()
                    }
                    Keys.onReleased: event => {
                        if (!event.isAutoRepeat && event.key === capture.modifierCandidate) {
                            event.accepted = true
                            capture.modifierCandidate = 0
                            if (backend.recordKeybind(recorder.presetId, event.key, event.modifiers, global.checked,
                                                       event.nativeScanCode, recorder.editingId))
                                recorder.close()
                        }
                    }
                }
            }
            RowLayout {
                visible: recorder.editingId !== ""
                AimButton {
                    text: qsTr("Remove")
                    onClicked: {
                        backend.removeKeybind(recorder.editingId)
                        recorder.close()
                    }
                }
                AimButton {
                    visible: backend.hyprland && recorder.binding?.desktop === true && !recorder.binding.desktopActive
                    text: qsTr("Copy Hyprland binding")
                    onClicked: backend.copyHyprlandBind(recorder.editingId)
                }
            }
            Caption {
                visible: backend.noticeError && backend.notice !== ""
                Layout.fillWidth: true
                color: "#a13330"
                wrapMode: Text.Wrap
                text: backend.notice
            }
        }
    }
}
