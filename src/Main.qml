import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    objectName: "mainWindow"
    width: 1160
    height: 800
    minimumWidth: 840
    minimumHeight: 560
    visible: true
    title: "Crosshairs"
    color: paletteUi.base
    Material.theme: paletteUi.light ? Material.Light : Material.Dark
    Material.accent: paletteUi.accent
    Material.background: paletteUi.base
    Material.foreground: paletteUi.text

    property int page: 0
    property bool favoritesOnly: false
    property bool quitWithoutSaving: false
    readonly property TextInput editingField: activeFocusItem as TextInput
    readonly property var pageTitles: [qsTr("Home"), qsTr("Crosshair Editor"), qsTr("Presets"),
                                       qsTr("Community Crosshairs"), qsTr("Settings")]
    readonly property var descriptions: [
        qsTr("Your Aim. Your Style. Your Crosshair."),
        qsTr("Fine-tune every detail. Changes appear live."),
        qsTr("Find a starting point or manage your own collection."),
        qsTr("Share and discover crosshairs through preset files."),
        qsTr("Make Crosshairs fit your setup.")
    ]
    onClosing: close => {
        if (!quitWithoutSaving && !backend.finish()) {
            close.accepted = false
            quitDialog.open()
        } else if (backend.overlayActive) {
            backend.toggleOverlay()
        }
    }

    QtObject {
        id: paletteUi
        readonly property bool system: backend.settings.theme === "system"
        readonly property bool light: system ? theme.light : backend.settings.theme === "light"
        readonly property color base: system ? theme.background : light ? "#f5f4fa" : "#101015"
        readonly property color panel: system && theme.colors.lighter_background ? theme.colors.lighter_background
                                       : light ? "#ffffff" : "#181820"
        readonly property color sidebar: system ? Qt.tint(base, light ? "#07000000" : "#0affffff")
                                         : light ? "#eeedf5" : "#13131a"
        readonly property color text: system ? theme.foreground : light ? "#201a32" : "#f4f1ff"
        readonly property color muted: Qt.tint(text, Qt.rgba(base.r, base.g, base.b, 0.30))
        readonly property color accent: system ? theme.accent : light ? "#5c3bb6" : "#b39aff"
        readonly property color ink: system ? theme.accentForeground : light ? "#ffffff" : "#171122"
        readonly property color tint: Qt.tint(panel, Qt.rgba(accent.r, accent.g, accent.b, 0.14))
        readonly property color line: Qt.tint(panel, Qt.rgba(text.r, text.g, text.b, 0.15))
        readonly property color hover: Qt.tint(panel, Qt.rgba(text.r, text.g, text.b, 0.07))
        readonly property int radius: system ? theme.radius : 10
    }

    Shortcut { sequence: "Ctrl+1"; onActivated: win.page = 0 }
    Shortcut { sequence: "Ctrl+2"; onActivated: win.page = 1 }
    Shortcut { sequence: "Ctrl+3"; onActivated: win.page = 2 }
    Shortcut { sequence: "Ctrl+4"; onActivated: win.page = 3 }
    Shortcut { sequence: "Ctrl+5"; onActivated: win.page = 4 }
    Shortcut { sequence: "Ctrl+O"; onActivated: backend.chooseImport() }
    Shortcut { sequence: "Ctrl+S"; onActivated: win.saveAs() }
    Shortcut { sequence: "Ctrl+Shift+O"; onActivated: backend.toggleOverlay() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Z"; enabled: win.page === 1 && !win.editingField; onActivated: backend.undo() }
    Shortcut { sequence: "Ctrl+Shift+Z"; enabled: win.page === 1 && !win.editingField; onActivated: backend.redo() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.open() }

    function saveAs() {
        nameDialog.presetId = ""
        nameField.text = ""
        nameDialog.open()
    }

    component AppDialog: Dialog {
        anchors.centerIn: parent
        width: 380
        modal: true
        focus: true
        Overlay.modal: Rectangle { color: "#99070710" }
        background: Rectangle {
            color: paletteUi.panel
            border.color: paletteUi.line
            radius: paletteUi.radius
        }
    }
    component Heading: Caption {
        color: paletteUi.text
        font.pixelSize: 17
        font.weight: Font.DemiBold
    }
    component Panel: Rectangle {
        color: paletteUi.panel
        border.color: paletteUi.line
        radius: paletteUi.radius
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: translator.rightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            spacing: 0
            Rectangle {
                Layout.preferredWidth: 222
                Layout.fillHeight: true
                color: paletteUi.sidebar
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 6
                    RowLayout {
                        Layout.topMargin: 13
                        Layout.bottomMargin: 27
                        spacing: 10
                        Image {
                            source: "qrc:/crosshairs.svg"
                            sourceSize: Qt.size(34, 34)
                            Layout.preferredWidth: 34
                            Layout.preferredHeight: 34
                        }
                        Heading { text: "Crosshairs"; font.pixelSize: 21 }
                    }
                    Caption {
                        text: qsTr("WORKSPACE")
                        font.pixelSize: 10
                        font.letterSpacing: 1.8
                        Layout.leftMargin: 12
                        Layout.bottomMargin: 5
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
                            text: ["⌂", "⊹", "▤", "◈", "⚙"][index] + "   " + modelData
                            onClicked: win.page = index
                        }
                    }
                    Item { Layout.fillHeight: true }
                    Panel {
                        Layout.fillWidth: true
                        implicitHeight: 68
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 3
                            Caption {
                                text: backend.overlayActive ? qsTr("●  Overlay on") : qsTr("○  Overlay off")
                                color: backend.overlayActive ? paletteUi.accent : paletteUi.text
                                font.weight: Font.DemiBold
                            }
                            Caption { text: qsTr("Ctrl+Shift+O"); font.pixelSize: 11 }
                        }
                    }
                }
            }
            Rectangle { Layout.fillHeight: true; Layout.preferredWidth: 1; color: paletteUi.line }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: 26
                spacing: 17
                RowLayout {
                    Layout.fillWidth: true
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Caption {
                            text: "C R O S S H A I R S   /   0" + (win.page + 1)
                            color: paletteUi.accent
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

                    ColumnLayout {
                        spacing: 15
                        AimPreview {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumHeight: 200
                            profile: backend.profile
                            zoom: 3.2
                        }
                        Panel {
                            Layout.fillWidth: true
                            implicitHeight: 92
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 16
                                spacing: 10
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Heading {
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                        text: backend.activeName || qsTr("Custom crosshair")
                                    }
                                    Caption {
                                        Layout.fillWidth: true
                                        wrapMode: Text.Wrap
                                        text: qsTr("Your active crosshair, ready to fine-tune.")
                                    }
                                }
                                AimButton { text: qsTr("Browse presets"); onClicked: win.page = 2 }
                                AimButton { primary: true; text: qsTr("Open editor"); onClicked: win.page = 1 }
                            }
                        }
                    }

                    RowLayout {
                        spacing: 12
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumWidth: 190
                            spacing: 10
                            AimPreview {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                profile: backend.profile
                            }
                            AimButton {
                                Layout.fillWidth: true
                                primary: true
                                text: qsTr("Save as preset")
                                onClicked: win.saveAs()
                            }
                            AimButton {
                                Layout.fillWidth: true
                                visible: backend.editingId !== ""
                                text: qsTr("Update saved preset")
                                onClicked: backend.updatePreset()
                            }
                        }
                        Panel {
                            Layout.preferredWidth: 360
                            Layout.fillHeight: true
                            ScrollView {
                                id: editorScroll
                                anchors.fill: parent
                                anchors.margins: 12
                                clip: true
                                contentWidth: availableWidth
                                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                                ScrollBar.vertical.policy: ScrollBar.AlwaysOn
                                ColumnLayout {
                                    width: editorScroll.availableWidth - 19
                                    spacing: 5
                                    Heading { text: qsTr("Geometry") }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Caption { text: qsTr("Shape"); Layout.fillWidth: true }
                                        ComboBox {
                                            objectName: "shapeSelect"
                                            implicitContentWidthPolicy: ComboBox.WidestText
                                            model: [qsTr("Cross"), qsTr("T-shape"), qsTr("Ring"), qsTr("Dot"), qsTr("Chevron"), qsTr("Square")]
                                            currentIndex: backend.profile.shape
                                            onActivated: index => backend.setProfile("shape", index)
                                            Accessible.name: qsTr("Shape")
                                        }
                                    }
                                    Repeater {
                                        model: [
                                            { key: "size", label: qsTr("Size"), min: 1, max: 40, unit: " px" },
                                            { key: "thickness", label: qsTr("Thickness"), min: 1, max: 12, unit: " px" },
                                            { key: "gap", label: qsTr("Gap"), min: 0, max: 30, unit: " px" },
                                            { key: "opacity", label: qsTr("Opacity"), min: 0, max: 100, unit: "%" },
                                            { key: "rotation", label: qsTr("Rotation"), min: 0, max: 359, unit: "°" }
                                        ]
                                        SliderRow {
                                            required property var modelData
                                            Layout.fillWidth: true
                                            label: modelData.label
                                            from: modelData.min
                                            to: modelData.max
                                            value: backend.profile[modelData.key]
                                            unit: modelData.unit
                                            onEdited: newValue => backend.setProfile(modelData.key, newValue)
                                        }
                                    }
                                    Switch {
                                        text: qsTr("Center dot")
                                        checked: backend.profile.centerDot
                                        onToggled: backend.setProfile("centerDot", checked)
                                    }
                                    Switch {
                                        text: qsTr("Dynamic pulse")
                                        checked: backend.profile.dynamic
                                        onToggled: backend.setProfile("dynamic", checked)
                                    }
                                    Caption {
                                        text: qsTr("Off = static. The pulse is an animation.")
                                        Layout.fillWidth: true
                                        wrapMode: Text.Wrap
                                    }
                                    Heading { text: qsTr("Appearance"); Layout.topMargin: 10 }
                                    ColorEditor {
                                        objectName: "crosshairColor"
                                        Layout.fillWidth: true
                                        label: qsTr("Crosshair color")
                                        value: backend.profile.color
                                        onEdited: hex => backend.setProfile("color", hex)
                                    }
                                    Switch {
                                        text: qsTr("Outline")
                                        checked: backend.profile.outline
                                        onToggled: backend.setProfile("outline", checked)
                                    }
                                    SliderRow {
                                        Layout.fillWidth: true
                                        visible: backend.profile.outline
                                        label: qsTr("Outline width")
                                        from: 1; to: 8
                                        value: backend.profile.outlineWidth
                                        unit: " px"
                                        onEdited: newValue => backend.setProfile("outlineWidth", newValue)
                                    }
                                    ColorEditor {
                                        Layout.fillWidth: true
                                        visible: backend.profile.outline
                                        label: qsTr("Outline color")
                                        value: backend.profile.outlineColor
                                        onEdited: hex => backend.setProfile("outlineColor", hex)
                                    }
                                }
                            }
                        }
                    }

                    ColumnLayout {
                        spacing: 12
                        RowLayout {
                            Layout.fillWidth: true
                            AimButton { text: qsTr("All presets"); selected: !win.favoritesOnly; onClicked: win.favoritesOnly = false }
                            AimButton { text: qsTr("Favorites"); selected: win.favoritesOnly; onClicked: win.favoritesOnly = true }
                            Item { Layout.fillWidth: true }
                            AimButton { text: qsTr("Import"); onClicked: backend.chooseImport() }
                            AimButton { text: qsTr("Save current"); primary: true; onClicked: win.saveAs() }
                        }
                        Caption { visible: presetGrid.count === 0; text: qsTr("No favorites yet. Mark a preset with the star.") }
                        GridView {
                            id: presetGrid
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            cellWidth: width / Math.max(2, Math.floor(width / 255))
                            cellHeight: 202
                            model: backend.presets.filter(preset => !win.favoritesOnly || preset.favorite)
                            ScrollBar.vertical: ScrollBar {}
                            delegate: Item {
                                required property var modelData
                                width: GridView.view.cellWidth
                                height: GridView.view.cellHeight
                                Panel {
                                    anchors.fill: parent
                                    anchors.rightMargin: 9
                                    anchors.bottomMargin: 9
                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.margins: 9
                                        spacing: 5
                                        AimPreview {
                                            Layout.fillWidth: true
                                            Layout.fillHeight: true
                                            profile: modelData.profile
                                            compact: true
                                            motion: false
                                            zoom: 1
                                        }
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Heading {
                                                Layout.fillWidth: true
                                                text: modelData.name
                                                elide: Text.ElideRight
                                            }
                                            AimButton {
                                                text: modelData.favorite ? "★" : "☆"
                                                Accessible.name: qsTr("Toggle favorite")
                                                implicitHeight: 29
                                                leftPadding: 8
                                                rightPadding: 8
                                                selected: modelData.favorite
                                                onClicked: backend.toggleFavorite(modelData.id)
                                            }
                                        }
                                        RowLayout {
                                            Layout.fillWidth: true
                                            AimButton {
                                                text: qsTr("Apply")
                                                primary: true
                                                implicitHeight: 32
                                                onClicked: backend.applyPreset(modelData.id)
                                            }
                                            AimButton {
                                                text: modelData.builtin ? qsTr("Customize") : qsTr("Edit")
                                                implicitHeight: 32
                                                onClicked: {
                                                    backend.applyPreset(modelData.id)
                                                    win.page = 1
                                                }
                                            }
                                            Item { Layout.fillWidth: true }
                                            AimButton {
                                                id: more
                                                text: "⋯"
                                                Accessible.name: qsTr("Preset actions")
                                                implicitHeight: 32
                                                leftPadding: 8
                                                rightPadding: 8
                                                onClicked: presetMenu.open()
                                                Menu {
                                                    id: presetMenu
                                                    y: more.height
                                                    MenuItem { text: qsTr("Export JSON"); onTriggered: backend.chooseExport(modelData.id) }
                                                    MenuItem {
                                                        text: qsTr("Rename")
                                                        visible: !modelData.builtin
                                                        height: visible ? implicitHeight : 0
                                                        onTriggered: {
                                                            nameDialog.presetId = modelData.id
                                                            nameField.text = modelData.name
                                                            nameDialog.open()
                                                        }
                                                    }
                                                    MenuItem {
                                                        text: qsTr("Delete")
                                                        visible: !modelData.builtin
                                                        height: visible ? implicitHeight : 0
                                                        onTriggered: {
                                                            deleteDialog.presetId = modelData.id
                                                            deleteDialog.presetName = modelData.name
                                                            deleteDialog.open()
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    ColumnLayout {
                        spacing: 12
                        Panel {
                            Layout.fillWidth: true
                            implicitHeight: communityIntro.implicitHeight + 36
                            ColumnLayout {
                                id: communityIntro
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 18
                                spacing: 9
                                Heading { text: qsTr("Share your aim") }
                                Caption {
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                    text: qsTr("Import a Crosshairs JSON shared with you, or export your current crosshair to share it. Imported designs also appear in Presets.")
                                }
                                RowLayout {
                                    AimButton { text: qsTr("Import shared crosshair"); primary: true; onClicked: backend.chooseImport() }
                                    AimButton { text: qsTr("Export current crosshair"); onClicked: backend.chooseExport("") }
                                }
                            }
                        }
                        Heading { text: qsTr("Imported crosshairs") }
                        Caption { visible: sharedList.count === 0; text: qsTr("No shared crosshairs imported yet.") }
                        ListView {
                            id: sharedList
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            model: backend.presets.filter(preset => preset.imported)
                            spacing: 7
                            clip: true
                            ScrollBar.vertical: ScrollBar {}
                            delegate: Panel {
                                required property var modelData
                                width: ListView.view.width - 8
                                height: 58
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 7
                                    AimPreview {
                                        Layout.preferredWidth: 62
                                        Layout.fillHeight: true
                                        profile: modelData.profile
                                        compact: true
                                        motion: false
                                    }
                                    Heading { text: modelData.name; Layout.fillWidth: true; elide: Text.ElideRight }
                                    AimButton { text: qsTr("Apply"); onClicked: backend.applyPreset(modelData.id) }
                                }
                            }
                        }
                    }

                    ScrollView {
                        id: settingsScroll
                        contentWidth: availableWidth
                        clip: true
                        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                        ColumnLayout {
                            width: settingsScroll.availableWidth - 19
                            spacing: 12
                            Panel {
                                Layout.fillWidth: true
                                implicitHeight: appearance.implicitHeight + 28
                                ColumnLayout {
                                    id: appearance
                                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                    anchors.margins: 14
                                    Heading { text: qsTr("Appearance") }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Caption { text: qsTr("Language"); Layout.fillWidth: true }
                                        ComboBox {
                                            readonly property var codes: ["system", "en", "de", "da"]
                                            Layout.preferredWidth: 196
                                            model: [qsTr("System"), "English", "Deutsch", "Dansk"]
                                            currentIndex: codes.indexOf(backend.settings.language)
                                            onActivated: index => backend.setSetting("language", codes[index])
                                            Accessible.name: qsTr("Language")
                                        }
                                    }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Caption { text: qsTr("Theme"); Layout.fillWidth: true }
                                        ComboBox {
                                            readonly property var codes: ["dark", "light", "system"]
                                            Layout.preferredWidth: 196
                                            model: [qsTr("Crosshairs Dark"), qsTr("Crosshairs Light"), qsTr("System")]
                                            currentIndex: codes.indexOf(backend.settings.theme)
                                            onActivated: index => backend.setSetting("theme", codes[index])
                                            Accessible.name: qsTr("Theme")
                                        }
                                    }
                                }
                            }
                            Panel {
                                Layout.fillWidth: true
                                implicitHeight: overlaySettings.implicitHeight + 28
                                ColumnLayout {
                                    id: overlaySettings
                                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                    anchors.margins: 14
                                    Heading { text: qsTr("Overlay") }
                                    Caption {
                                        Layout.fillWidth: true
                                        wrapMode: Text.Wrap
                                        text: qsTr("Click-through Wayland overlay for Hyprland. Use only in games that allow overlays.")
                                    }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Caption { text: qsTr("Monitor"); Layout.fillWidth: true }
                                        ComboBox {
                                            readonly property var names: [""].concat(Array.from(backend.screens))
                                            Layout.preferredWidth: 196
                                            model: [qsTr("Primary monitor")].concat(Array.from(backend.screens))
                                            currentIndex: Math.max(0, names.indexOf(backend.settings.screen))
                                            onActivated: index => backend.setSetting("screen", names[index])
                                            Accessible.name: qsTr("Monitor")
                                        }
                                    }
                                    Repeater {
                                        model: [
                                            { key: "scale", label: qsTr("Scale"), min: 25, max: 300, unit: "%" },
                                            { key: "offsetX", label: qsTr("Horizontal offset"), min: -400, max: 400, unit: " px" },
                                            { key: "offsetY", label: qsTr("Vertical offset"), min: -400, max: 400, unit: " px" }
                                        ]
                                        SliderRow {
                                            required property var modelData
                                            Layout.fillWidth: true
                                            labelWidth: 150
                                            label: modelData.label
                                            from: modelData.min
                                            to: modelData.max
                                            value: backend.settings[modelData.key]
                                            unit: modelData.unit
                                            onEdited: newValue => backend.setSetting(modelData.key, newValue)
                                        }
                                    }
                                    AimButton { text: qsTr("Center overlay"); onClicked: backend.centerOverlay() }
                                }
                            }
                            Panel {
                                Layout.fillWidth: true
                                implicitHeight: systemSettings.implicitHeight + 28
                                ColumnLayout {
                                    id: systemSettings
                                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                    anchors.margins: 14
                                    Heading { text: qsTr("System") }
                                    Switch {
                                        text: qsTr("Launch at login")
                                        checked: backend.settings.autostart
                                        onToggled: {
                                            backend.setAutostart(checked)
                                            checked = Qt.binding(() => backend.settings.autostart)
                                        }
                                    }
                                    Switch {
                                        text: qsTr("Automatically check for updates")
                                        checked: backend.settings.autoUpdates
                                        enabled: backend.updateSupported
                                        onToggled: {
                                            backend.setSetting("autoUpdates", checked)
                                            checked = Qt.binding(() => backend.settings.autoUpdates)
                                        }
                                    }
                                    Caption {
                                        Layout.fillWidth: true
                                        wrapMode: Text.Wrap
                                        text: backend.updateSupported
                                              ? qsTr("Checks available when Crosshairs is packaged. Install updates with Omarchy.")
                                              : qsTr("This local build has no update channel. Update it by installing a newer build.")
                                    }
                                    AimButton {
                                        text: qsTr("Check now")
                                        visible: backend.updateSupported
                                        enabled: !backend.updateBusy
                                        onClicked: backend.checkUpdates()
                                    }
                                    AimButton { text: qsTr("Reset settings"); onClicked: resetDialog.open() }
                                }
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: backend.notice !== ""
                    Caption {
                        Layout.fillWidth: true
                        color: backend.noticeError ? paletteUi.text : paletteUi.accent
                        wrapMode: Text.Wrap
                        text: backend.notice
                    }
                    AimButton { text: qsTr("Dismiss"); implicitHeight: 31; onClicked: backend.clearNotice() }
                }
            }
        }
    }

    AppDialog {
        id: nameDialog
        objectName: "nameDialog"
        property string presetId: ""
        title: presetId ? qsTr("Rename preset") : qsTr("Save preset")
        standardButtons: Dialog.Cancel
        onOpened: { nameField.forceActiveFocus(); nameField.selectAll() }
        contentItem: ColumnLayout {
            implicitWidth: 340
            TextField {
                id: nameField
                objectName: "presetName"
                Layout.fillWidth: true
                placeholderText: qsTr("Preset name")
                maximumLength: 48
                onAccepted: if (saveName.enabled) saveName.clicked()
            }
            AimButton {
                id: saveName
                Layout.fillWidth: true
                text: qsTr("Save")
                primary: true
                enabled: nameField.text.trim().length > 0
                onClicked: {
                    const saved = nameDialog.presetId
                                ? backend.renamePreset(nameDialog.presetId, nameField.text)
                                : backend.savePreset(nameField.text)
                    if (saved)
                        nameDialog.close()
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
        contentItem: Caption { wrapMode: Text.Wrap; text: qsTr("The current crosshair changes could not be saved.") }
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
            text: qsTr("Ctrl+1–5  Navigate\nCtrl+S  Save preset\nCtrl+O  Import preset\nCtrl+Shift+O  Toggle overlay\nCtrl+Z / Ctrl+Shift+Z  Undo / Redo\nCtrl+Q  Quit")
        }
    }
}
