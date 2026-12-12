import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: settings
    signal reset
    signal quit
    property int section: 0
    property bool positionControls: false
    spacing: 12

    RowLayout {
        Layout.fillWidth: true
        Repeater {
            model: [qsTr("Overlay"), qsTr("Appearance"), qsTr("Application")]
            AimButton {
                required property int index
                required property string modelData
                objectName: "settingsSection" + index
                text: modelData
                selected: settings.section === index
                onClicked: settings.section = index
            }
        }
        Item {
            Layout.fillWidth: true
        }
    }

    ScrollView {
        id: viewport
        Layout.fillWidth: true
        Layout.fillHeight: true
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            width: Math.min(viewport.availableWidth - 12, 760)
            spacing: 12
            SettingCard {
                visible: settings.section === 1
                Heading {
                    text: qsTr("Appearance")
                }
                RowLayout {
                    Layout.fillWidth: true
                    Caption {
                        text: qsTr("Language")
                        Layout.fillWidth: true
                    }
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
                    Caption {
                        text: qsTr("Theme")
                        Layout.fillWidth: true
                    }
                    ComboBox {
                        readonly property var codes: ["light", "dark", "system"]
                        Layout.preferredWidth: 180
                        model: [qsTr("White"), qsTr("Dark"), qsTr("System")]
                        currentIndex: codes.indexOf(backend.settings.theme)
                        onActivated: index => backend.setSetting("theme", codes[index])
                        Accessible.name: qsTr("Theme")
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    ColorEditor {
                        Layout.fillWidth: true
                        Layout.maximumWidth: 380
                        label: qsTr("App accent color")
                        showChannels: false
                        value: paletteUi.accent
                        onEdited: hex => backend.setSetting("accentColor", hex)
                    }
                    AimButton {
                        text: qsTr("Use theme accent")
                        enabled: backend.settings.accentColor !== ""
                        onClicked: backend.setSetting("accentColor", "")
                    }
                }
            }
            SettingCard {
                visible: settings.section === 0
                Heading {
                    text: qsTr("Overlay")
                }
                RowLayout {
                    Layout.fillWidth: true
                    Caption {
                        text: qsTr("Monitor")
                        Layout.fillWidth: true
                    }
                    ComboBox {
                        readonly property var names: [""].concat(Array.from(backend.screens))
                        Layout.preferredWidth: 180
                        model: [qsTr("Primary monitor")].concat(Array.from(backend.screens))
                        currentIndex: Math.max(0, names.indexOf(backend.settings.screen))
                        onActivated: index => backend.setSetting("screen", names[index])
                        Accessible.name: qsTr("Monitor")
                    }
                }
                SliderRow {
                    Layout.fillWidth: true
                    labelWidth: 152
                    label: qsTr("Scale")
                    from: 25
                    to: 300
                    value: backend.settings.scale
                    unit: "%"
                    onEdited: next => backend.setSetting("scale", next)
                }
                Switch {
                    text: qsTr("Show overlay when Crosshairs starts")
                    checked: backend.settings.startOverlay
                    onToggled: backend.setSetting("startOverlay", checked)
                }
                Switch {
                    text: qsTr("Keep overlay on when the window closes")
                    checked: backend.settings.keepOverlay
                    onToggled: backend.setSetting("keepOverlay", checked)
                }
                Caption {
                    visible: backend.settings.keepOverlay
                    text: qsTr("Reopen Crosshairs from the launcher. Ctrl+Q quits the app and overlay.")
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                }
                RowLayout {
                    Layout.fillWidth: true
                    AimButton {
                        text: qsTr("Center overlay")
                        onClicked: backend.centerOverlay()
                    }
                    AimButton {
                        objectName: "overlayPosition"
                        selected: settings.positionControls
                        text: settings.positionControls ? qsTr("Hide position controls") : qsTr("Adjust position")
                        onClicked: settings.positionControls = !settings.positionControls
                    }
                }
                ColumnLayout {
                    visible: settings.positionControls
                    Layout.fillWidth: true
                    SliderRow {
                        objectName: "overlayOffsetX"
                        Layout.fillWidth: true
                        labelWidth: 152
                        label: qsTr("Horizontal offset")
                        from: -400
                        to: 400
                        value: backend.settings.offsetX
                        unit: " px"
                        onEdited: next => backend.setSetting("offsetX", next)
                    }
                    SliderRow {
                        Layout.fillWidth: true
                        labelWidth: 152
                        label: qsTr("Vertical offset")
                        from: -400
                        to: 400
                        value: backend.settings.offsetY
                        unit: " px"
                        onEdited: next => backend.setSetting("offsetY", next)
                    }
                }
            }
            SettingCard {
                visible: settings.section === 2
                Heading {
                    text: qsTr("Application")
                }
                Switch {
                    text: qsTr("Automatically save the current design")
                    checked: backend.settings.autoSave
                    onToggled: backend.setSetting("autoSave", checked)
                }
                Switch {
                    text: qsTr("Launch at login")
                    checked: backend.settings.autostart
                    onToggled: {
                        backend.setAutostart(checked);
                        checked = Qt.binding(() => backend.settings.autostart);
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
                RowLayout {
                    Layout.fillWidth: true
                    AimButton {
                        text: qsTr("Reset settings")
                        onClicked: settings.reset()
                    }
                    AimButton {
                        text: qsTr("Quit Crosshairs")
                        onClicked: settings.quit()
                    }
                }
            }
        }
    }

    component SettingCard: Surface {
        default property alias childrenInCard: content.data
        Layout.fillWidth: true
        implicitHeight: content.implicitHeight + 32
        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: 16
            spacing: 10
        }
    }
}
