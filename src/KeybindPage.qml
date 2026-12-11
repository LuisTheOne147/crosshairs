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
                    text: qsTr("Use a function key or a combination such as Ctrl+Alt+1. Enable desktop-wide shortcuts to switch designs when the app is in the background.")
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
        onOpened: capture.forceActiveFocus()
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
                    anchors.fill: parent
                    activeFocusOnTab: true
                    Caption { anchors.centerIn: parent; text: qsTr("Press your shortcut now") }
                    Keys.onPressed: event => {
                        if (event.key === Qt.Key_Escape) {
                            event.accepted = true
                            recorder.close()
                        } else if (backend.recordKeybind(recorder.presetId, event.key, event.modifiers, global.checked)) {
                            event.accepted = true
                            recorder.close()
                        } else if (event.key !== Qt.Key_Tab && event.key !== Qt.Key_Backtab) {
                            event.accepted = true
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
