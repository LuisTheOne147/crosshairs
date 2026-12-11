import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    objectName: "mainWindow"
    width: 1220
    height: 850
    minimumWidth: 1000
    minimumHeight: 620
    visible: true
    title: "Crosshairs"
    color: paletteUi.base
    Material.theme: Material.Light
    Material.accent: paletteUi.accent
    Material.background: paletteUi.base
    Material.foreground: paletteUi.text

    property int page: 0
    property bool quitWithoutSaving: false
    readonly property TextInput editingField: activeFocusItem as TextInput
    readonly property var pageTitles: [qsTr("Home"), qsTr("Crosshair Editor"), qsTr("My Crosshairs"),
                                       qsTr("Keybinds"), qsTr("Presets"), qsTr("Settings")]
    readonly property var descriptions: [
        qsTr("Your Aim. Your Style. Your Crosshair."),
        qsTr("Build a crosshair from individual shapes and see every change live."),
        qsTr("Organize and manage the designs you have saved."),
        qsTr("Switch designs instantly with your own shortcuts."),
        qsTr("Explore built-in designs and your saved crosshairs."),
        qsTr("Make Crosshairs fit your setup.")
    ]

    QtObject {
        id: paletteUi
        readonly property color base: "#FFFFFF"
        readonly property color panel: "#FFFFFF"
        readonly property color sidebar: "#F5F5F7"
        readonly property color text: "#171717"
        readonly property color muted: "#575b65"
        readonly property color accent: "#6C9EFF"
        readonly property color ink: "#FFFFFF"
        readonly property color tint: "#E8F0FF"
        readonly property color line: "#E5E5E7"
        readonly property color hover: "#F0F4FB"
        readonly property int radius: 11
    }

    onClosing: close => {
        if (!quitWithoutSaving && !backend.finish()) {
            close.accepted = false
            quitDialog.open()
        } else if (backend.overlayActive) {
            backend.toggleOverlay()
        }
    }

    Shortcut { sequence: "Ctrl+1"; onActivated: win.page = 0 }
    Shortcut { sequence: "Ctrl+2"; onActivated: win.page = 1 }
    Shortcut { sequence: "Ctrl+3"; onActivated: win.page = 2 }
    Shortcut { sequence: "Ctrl+4"; onActivated: win.page = 3 }
    Shortcut { sequence: "Ctrl+5"; onActivated: win.page = 4 }
    Shortcut { sequence: "Ctrl+6"; onActivated: win.page = 5 }
    Shortcut { sequence: "Ctrl+O"; onActivated: backend.chooseImport() }
    Shortcut { sequence: "Ctrl+S"; onActivated: win.saveAs() }
    Shortcut { sequence: "Ctrl+Shift+O"; onActivated: backend.toggleOverlay() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Z"; enabled: win.page === 1 && !win.editingField; onActivated: backend.undo() }
    Shortcut { sequence: "Ctrl+Shift+Z"; enabled: win.page === 1 && !win.editingField; onActivated: backend.redo() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.open() }
    Shortcut { sequence: "F1"; enabled: !backend.keybinds.some(bind => bind.sequence === "F1"); onActivated: help.open() }

    Instantiator {
        model: backend.keybinds
        delegate: Shortcut {
            required property var modelData
            sequence: modelData.sequence
            enabled: !modelData.desktopActive && !win.editingField && !bindCapture.active
            autoRepeat: false
            onActivated: backend.applyPreset(modelData.id)
        }
    }

    function saveAs() { editName("", "", false) }
    function editName(id, name, category) {
        nameDialog.presetId = id
        nameDialog.category = category
        nameField.text = name
        nameDialog.open()
    }
    function removePreset(id, name) {
        deleteDialog.presetId = id
        deleteDialog.presetName = name
        deleteDialog.open()
    }

    component AppDialog: Dialog {
        anchors.centerIn: parent
        width: 400
        modal: true
        focus: true
        Overlay.modal: Rectangle { color: "#450F172A" }
        background: Surface {}
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: translator.rightToLeft
        LayoutMirroring.childrenInherit: true
        RowLayout {
            anchors.fill: parent
            spacing: 0
            Rectangle {
                Layout.preferredWidth: 210
                Layout.fillHeight: true
                color: paletteUi.sidebar
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 7
                    RowLayout {
                        Layout.topMargin: 13
                        Layout.bottomMargin: 23
                        spacing: 9
                        Image {
                            source: "qrc:/crosshairs.svg"
                            sourceSize: Qt.size(34, 34)
                            Layout.preferredWidth: 34
                            Layout.preferredHeight: 34
                        }
                        Heading { text: "Crosshairs"; font.pixelSize: 20; font.weight: Font.Bold }
                    }
                    Caption {
                        text: qsTr("WORKSPACE")
                        font.pixelSize: 10
                        font.letterSpacing: 1.5
                        Layout.leftMargin: 11
                    }
                    Repeater {
                        model: win.pageTitles
                        AimButton {
                            required property int index
                            required property string modelData
                            objectName: "nav" + index
                            Layout.fillWidth: true
                            navigation: true
                            selected: win.page === index
                            text: ["⌂", "⊹", "▤", "⌨", "◈", "⚙"][index] + "   " + modelData
                            onClicked: win.page = index
                        }
                    }
                    Item { Layout.fillHeight: true }
                    Surface {
                        Layout.fillWidth: true
                        implicitHeight: 65
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 3
                            Heading {
                                text: backend.overlayActive ? qsTr("●  Overlay on") : qsTr("○  Overlay off")
                                font.pixelSize: 13
                            }
                            Caption { text: "Ctrl+Shift+O"; font.pixelSize: 11 }
                        }
                    }
                }
            }
            Rectangle { Layout.fillHeight: true; Layout.preferredWidth: 1; color: paletteUi.line }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: 24
                spacing: 14
                RowLayout {
                    Layout.fillWidth: true
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3
                        Caption {
                            text: "C R O S S H A I R S    /    0" + (win.page + 1)
                            color: "#446bb4"
                            font.pixelSize: 10
                            font.weight: Font.Bold
                        }
                        Heading {
                            objectName: "pageTitle"
                            text: win.pageTitles[win.page]
                            font.pixelSize: 32
                            font.weight: Font.Bold
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Caption { text: win.descriptions[win.page]; Layout.fillWidth: true; wrapMode: Text.Wrap }
                    }
                    AimButton {
                        objectName: "overlayToggle"
                        primary: !backend.overlayActive
                        text: backend.overlayActive ? qsTr("Disable overlay") : qsTr("Enable overlay")
                        onClicked: backend.toggleOverlay()
                    }
                }

                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: win.page
                    HomePage { onEdit: win.page = 1; onBrowse: win.page = 4 }
                    EditorPage { onSaveAs: win.saveAs() }
                    LibraryPage {
                        ownOnly: true
                        onSaveAs: win.saveAs()
                        onEdit: win.page = 1
                        onRename: (id, name) => win.editName(id, name, false)
                        onCategorize: (id, category) => win.editName(id, category, true)
                        onRemove: (id, name) => win.removePreset(id, name)
                    }
                    KeybindPage { id: bindCapture }
                    LibraryPage {
                        onSaveAs: win.saveAs()
                        onEdit: win.page = 1
                        onRename: (id, name) => win.editName(id, name, false)
                        onCategorize: (id, category) => win.editName(id, category, true)
                        onRemove: (id, name) => win.removePreset(id, name)
                    }
                    SettingsPage { onReset: resetDialog.open(); onKeybinds: win.page = 3 }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: backend.notice !== ""
                    Caption {
                        Layout.fillWidth: true
                        color: backend.noticeError ? "#a13330" : "#345fa4"
                        wrapMode: Text.Wrap
                        text: backend.notice
                    }
                    AimButton { text: qsTr("Dismiss"); implicitHeight: 32; onClicked: backend.clearNotice() }
                }
            }
        }
    }

    AppDialog {
        id: nameDialog
        objectName: "nameDialog"
        property string presetId: ""
        property bool category: false
        title: category ? qsTr("Set category") : presetId ? qsTr("Rename preset") : qsTr("Save preset")
        standardButtons: Dialog.Cancel
        onOpened: { nameField.forceActiveFocus(); nameField.selectAll() }
        contentItem: ColumnLayout {
            TextField {
                id: nameField
                objectName: "presetName"
                Layout.fillWidth: true
                placeholderText: nameDialog.category ? qsTr("Category name") : qsTr("Preset name")
                maximumLength: 48
                onAccepted: if (saveName.enabled) saveName.clicked()
            }
            AimButton {
                id: saveName
                Layout.fillWidth: true
                text: qsTr("Save")
                primary: true
                enabled: nameDialog.category || nameField.text.trim().length > 0
                onClicked: {
                    const saved = nameDialog.category ? backend.setCategory(nameDialog.presetId, nameField.text)
                                : nameDialog.presetId ? backend.renamePreset(nameDialog.presetId, nameField.text)
                                : backend.savePreset(nameField.text)
                    if (saved) nameDialog.close()
                }
            }
        }
    }
    AppDialog {
        id: deleteDialog
        property string presetId: ""
        property string presetName: ""
        title: qsTr("Delete preset?")
        standardButtons: Dialog.Yes | Dialog.Cancel
        contentItem: Caption { text: qsTr("Delete “%1” from your library?").arg(deleteDialog.presetName); wrapMode: Text.Wrap }
        onAccepted: backend.deletePreset(presetId)
    }
    AppDialog {
        id: resetDialog
        title: qsTr("Reset settings?")
        standardButtons: Dialog.Yes | Dialog.Cancel
        contentItem: Caption {
            wrapMode: Text.Wrap
            text: qsTr("Restores appearance, overlay, startup and update defaults. Presets and your current crosshair are kept.")
        }
        onAccepted: backend.resetSettings()
    }
    AppDialog {
        id: quitDialog
        title: qsTr("Quit without saving?")
        standardButtons: Dialog.Yes | Dialog.Cancel
        contentItem: Caption { wrapMode: Text.Wrap; text: qsTr("The current crosshair has unsaved changes.") }
        onAccepted: {
            win.quitWithoutSaving = true
            win.close()
        }
    }
    AppDialog {
        id: help
        objectName: "help"
        title: qsTr("Keyboard shortcuts")
        standardButtons: Dialog.Close
        contentItem: Caption {
            text: qsTr("Ctrl+1–6  Navigate\nCtrl+S  Save preset\nCtrl+O  Import preset\nCtrl+Shift+O  Toggle overlay\nCtrl+Z / Ctrl+Shift+Z  Undo / Redo\nCtrl+Q  Quit")
        }
    }
}
