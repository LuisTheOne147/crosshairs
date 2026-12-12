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
    Material.theme: paletteUi.dark ? Material.Dark : Material.Light
    Material.accent: paletteUi.accent
    Material.background: paletteUi.base
    Material.foreground: paletteUi.text

    property int page: 0
    property bool quitWithoutSaving: false
    property bool quitRequested: false
    readonly property TextInput editingField: activeFocusItem as TextInput
    readonly property bool localInputEnabled: !editingField && !bindCapture.active && !nameDialog.opened
        && !help.opened && !resetDialog.opened && !deleteDialog.opened && !quitDialog.opened
    readonly property var pageTitles: [qsTr("Home"), qsTr("Crosshair Editor"), qsTr("My Crosshairs"),
                                       qsTr("Keybinds"), qsTr("Presets"), qsTr("Settings")]
    readonly property var pageIcons: ["⌂", "⊹", "▤", "⌨", "◈", "⚙"]
    readonly property var descriptions: [
        qsTr("Your crosshair, overlay, and shortcuts at a glance."),
        qsTr("Build a crosshair from individual shapes and see every change live."),
        qsTr("Organize and manage the designs you have saved."),
        qsTr("Switch designs instantly with your own shortcuts."),
        qsTr("Browse the built-in black-and-white crosshairs."),
        qsTr("Make Crosshairs fit your setup.")
    ]

    QtObject {
        id: paletteUi
        readonly property bool system: backend.settings.theme === "system"
        readonly property bool dark: system ? !theme.light : backend.settings.theme === "dark"
        readonly property color base: system ? theme.background : dark ? "#101015" : "#FFFFFF"
        readonly property color panel: system && theme.colors.lighter_background ? theme.colors.lighter_background
                                       : dark ? "#181820" : "#FFFFFF"
        readonly property color sidebar: system ? Qt.tint(base, dark ? "#0affffff" : "#07000000")
                                        : dark ? "#13131a" : "#F5F5F7"
        readonly property color text: system ? theme.foreground : dark ? "#f4f1ff" : "#171717"
        readonly property color muted: system ? Qt.tint(text, Qt.rgba(base.r, base.g, base.b, 0.26))
                                       : dark ? "#b9b6c4" : "#575b65"
        readonly property color accent: backend.settings.accentColor
            || (system ? theme.accent : dark ? "#b39aff" : "#6C9EFF")
        readonly property color primary: dark ? accent : text
        readonly property color ink: dark && (0.2126 * primary.r + 0.7152 * primary.g + 0.0722 * primary.b > 0.52)
                                     ? "#171717" : "#FFFFFF"
        readonly property color tint: Qt.tint(panel, Qt.rgba(accent.r, accent.g, accent.b, 0.16))
        readonly property color cardTint: Qt.tint(panel, Qt.rgba(accent.r, accent.g, accent.b, 0.08))
        readonly property color line: dark || system
            ? Qt.tint(panel, Qt.rgba(text.r, text.g, text.b, 0.15)) : "#E5E5E7"
        readonly property color hover: dark || system
            ? Qt.tint(panel, Qt.rgba(text.r, text.g, text.b, 0.07)) : "#F0F4FB"
        readonly property int radius: system ? theme.radius : 14
    }

    Component.onCompleted: backend.observeInput(win)
    onClosing: close => {
        if (!quitWithoutSaving && !backend.finish()) {
            close.accepted = false
            if (!win.visible)
                win.show()
            quitDialog.open()
        } else if (!quitRequested && backend.overlayActive && backend.settings.keepOverlay) {
            close.accepted = false
            win.hide()
        } else if (backend.overlayActive) {
            backend.toggleOverlay()
        }
    }
    function requestQuit() {
        quitRequested = true
        if (!win.visible)
            win.show()
        win.close()
    }

    component AppShortcut: Shortcut { enabled: !bindCapture.active }
    AppShortcut { sequence: "Ctrl+1"; onActivated: win.page = 0 }
    AppShortcut { sequence: "Ctrl+2"; onActivated: win.page = 1 }
    AppShortcut { sequence: "Ctrl+3"; onActivated: win.page = 2 }
    AppShortcut { sequence: "Ctrl+4"; onActivated: win.page = 3 }
    AppShortcut { sequence: "Ctrl+5"; onActivated: win.page = 4 }
    AppShortcut { sequence: "Ctrl+6"; onActivated: win.page = 5 }
    AppShortcut { sequence: "Ctrl+O"; onActivated: backend.chooseImport() }
    AppShortcut { sequence: "Ctrl+S"; onActivated: win.saveAs() }
    AppShortcut { sequence: "Ctrl+Shift+O"; onActivated: backend.toggleOverlay() }
    AppShortcut { sequence: "Ctrl+Q"; onActivated: win.requestQuit() }
    AppShortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Z"; enabled: !bindCapture.active && win.page === 1 && !win.editingField; onActivated: backend.undo() }
    Shortcut { sequence: "Ctrl+Shift+Z"; enabled: !bindCapture.active && win.page === 1 && !win.editingField; onActivated: backend.redo() }
    AppShortcut { sequence: "Ctrl+?"; onActivated: help.open() }
    Shortcut { sequence: "F1"; enabled: !bindCapture.active && !backend.keybinds.some(bind => bind.sequence === "F1"); onActivated: help.open() }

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
                Layout.preferredWidth: 204
                Layout.fillHeight: true
                gradient: Gradient {
                    GradientStop { position: 0; color: paletteUi.sidebar }
                    GradientStop { position: 1; color: paletteUi.base }
                }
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
                            text: win.pageIcons[index] + "   " + modelData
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
                            color: paletteUi.dark ? paletteUi.accent : "#446bb4"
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
                    HomePage {
                        titles: win.pageTitles
                        descriptions: win.descriptions
                        icons: win.pageIcons
                        onNavigate: page => win.page = page
                    }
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
                        onEdit: win.page = 1
                    }
                    SettingsPage { onReset: resetDialog.open(); onQuit: win.requestQuit() }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: backend.notice !== ""
                    Caption {
                        Layout.fillWidth: true
                        color: backend.noticeError ? (paletteUi.dark ? "#ffaaa5" : "#a13330")
                                                   : (paletteUi.dark ? paletteUi.accent : "#345fa4")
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
            win.requestQuit()
        }
        onRejected: win.quitRequested = false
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
