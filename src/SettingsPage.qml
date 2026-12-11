import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: settings
    signal reset()
    signal keybinds()
    signal quit()
    contentWidth: availableWidth
    clip: true
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    ColumnLayout {
        width: settings.availableWidth - 14
        spacing: 12
        SettingCard {
            Heading { text: qsTr("Appearance") }
            RowLayout {
                Layout.fillWidth: true
                Caption { text: qsTr("Language"); Layout.fillWidth: true }
                ComboBox {
                    readonly property var codes: ["system", "en", "de", "da"]
                    Layout.preferredWidth: 180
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
                    readonly property var codes: ["light", "dark", "system"]
                    Layout.preferredWidth: 180
                    model: [qsTr("White"), qsTr("Dark"), qsTr("System")]
                    currentIndex: codes.indexOf(backend.settings.theme)
                    onActivated: index => backend.setSetting("theme", codes[index])
                    Accessible.name: qsTr("Theme")
                }
            }
            ColorEditor {
                Layout.preferredWidth: 300
                Layout.maximumWidth: parent.width
                label: qsTr("App accent color")
                value: paletteUi.accent
                onEdited: hex => backend.setSetting("accentColor", hex)
            }
            AimButton {
                text: qsTr("Use theme accent")
                enabled: backend.settings.accentColor !== ""
                onClicked: backend.setSetting("accentColor", "")
            }
        }
        SettingCard {
            Heading { text: qsTr("Overlay") }
            Caption {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("Uses supported Wayland or X11 desktop surfaces. Use only in games that allow overlays.")
            }
            RowLayout {
                Layout.fillWidth: true
                Caption { text: qsTr("Monitor"); Layout.fillWidth: true }
                ComboBox {
                    readonly property var names: [""].concat(Array.from(backend.screens))
                    Layout.preferredWidth: 180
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
                    labelWidth: 152
                    label: modelData.label
                    from: modelData.min
                    to: modelData.max
                    value: backend.settings[modelData.key]
                    unit: modelData.unit
                    onEdited: next => backend.setSetting(modelData.key, next)
                }
            }
            AimButton { text: qsTr("Center overlay"); onClicked: backend.centerOverlay() }
            Switch {
                text: qsTr("Keep overlay on when the window closes")
                checked: backend.settings.keepOverlay
                onToggled: backend.setSetting("keepOverlay", checked)
            }
            Caption {
                text: qsTr("Reopen Crosshairs from the launcher. Ctrl+Q quits the app and overlay.")
                Layout.fillWidth: true
                wrapMode: Text.Wrap
            }
        }
        SettingCard {
            Heading { text: qsTr("Application") }
            Switch {
                text: qsTr("Automatically save the current design")
                checked: backend.settings.autoSave
                onToggled: backend.setSetting("autoSave", checked)
            }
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
                visible: backend.updateSupported
                checked: backend.settings.autoUpdates
                onToggled: backend.setSetting("autoUpdates", checked)
            }
            AimButton {
                text: qsTr("Check now")
                visible: backend.updateSupported
                enabled: !backend.updateBusy
                onClicked: backend.checkUpdates()
            }
            AimButton { text: qsTr("Manage keybinds"); onClicked: settings.keybinds() }
            AimButton { text: qsTr("Reset settings"); onClicked: settings.reset() }
            AimButton { text: qsTr("Quit Crosshairs"); onClicked: settings.quit() }
        }
    }

    component SettingCard: Surface {
        default property alias childrenInCard: content.data
        Layout.fillWidth: true
        implicitHeight: content.implicitHeight + 24
        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: 12
            spacing: 5
        }
    }
}
