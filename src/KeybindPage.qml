import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: binds
    readonly property bool active: recorder.opened
    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        Surface {
            Layout.fillWidth: true
            implicitHeight: intro.implicitHeight + 24
            ColumnLayout {
                id: intro
                anchors.fill: parent
                anchors.margins: 12
                Heading { text: qsTr("Crosshair switching") }
                Caption {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("Record a keyboard key, a mouse button, or a combination. Desktop-wide bindings depend on your Linux session.")
                }
                Caption {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: backend.shortcutStatus
                }
                AimButton {
                    visible: backend.keybinds.some(bind => bind.desktop)
                    text: qsTr("Register desktop shortcuts")
                    onClicked: backend.registerDesktopShortcuts()
                }
            }
        }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            model: backend.presets
            ScrollBar.vertical: ScrollBar {}
            delegate: Surface {
                id: entry
                required property var modelData
                readonly property var binding: backend.keybinds.find(bind => bind.id === modelData.id)
                width: ListView.view.width - 9
                height: 52
                border.color: backend.activeId === modelData.id ? paletteUi.accent : paletteUi.line
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 7
                    Heading {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: entry.modelData.name
                        font.pixelSize: 14
                    }
                    Caption {
                        text: entry.binding ? (entry.binding.trigger || entry.binding.sequence) : qsTr("Unassigned")
                        font.family: "monospace"
                    }
                    AimButton {
                        objectName: "recordShortcut-" + entry.modelData.id
                        implicitHeight: 34
                        text: qsTr("Record shortcut")
                        onClicked: {
                            recorder.presetId = entry.modelData.id
                            recorder.presetName = entry.modelData.name
                            global.checked = !!entry.binding && entry.binding.desktop
                            recorder.open()
                        }
                    }
                    AimButton {
                        visible: backend.hyprland && !!entry.binding && entry.binding.desktop
                        implicitHeight: 34
                        text: qsTr("Copy Hyprland binding")
                        onClicked: backend.copyHyprlandBind(entry.modelData.id)
                    }
                    AimButton {
                        visible: !!entry.binding
                        implicitHeight: 34
                        text: qsTr("Remove")
                        onClicked: backend.removeKeybind(entry.modelData.id)
                    }
                }
            }
        }
    }

    Dialog {
        id: recorder
        objectName: "shortcutRecorder"
        property string presetId
        property string presetName
        title: qsTr("Shortcut for %1").arg(presetName)
        modal: true
        focus: true
        standardButtons: Dialog.Cancel
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 410
        closePolicy: Popup.NoAutoClose
        background: Surface {}
        onOpened: { capture.modifierCandidate = 0; capture.forceActiveFocus() }
        contentItem: ColumnLayout {
            CheckBox {
                id: global
                text: qsTr("Desktop-wide")
                onToggled: capture.forceActiveFocus()
            }
            Surface {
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
                    Caption { anchors.centerIn: parent; text: qsTr("Press a key or click a mouse button here") }
                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.AllButtons
                        onPressed: mouse => {
                            capture.modifierCandidate = 0
                            if (backend.recordMousebind(recorder.presetId, mouse.button, mouse.modifiers, global.checked))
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
                        if (backend.recordKeybind(recorder.presetId, event.key, event.modifiers, global.checked, event.nativeScanCode))
                            recorder.close()
                    }
                    Keys.onReleased: event => {
                        if (!event.isAutoRepeat && event.key === capture.modifierCandidate) {
                            event.accepted = true
                            capture.modifierCandidate = 0
                            if (backend.recordKeybind(recorder.presetId, event.key, event.modifiers, global.checked, event.nativeScanCode))
                                recorder.close()
                        }
                    }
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
