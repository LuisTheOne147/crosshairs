import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: home
    signal edit()
    signal browse()
    spacing: 13

    AimPreview {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: 125
        profile: backend.profile
        zoom: 3
    }

    Surface {
        Layout.fillWidth: true
        implicitHeight: 68
        RowLayout {
            anchors.fill: parent
            anchors.margins: 12
            Heading {
                text: backend.activeName || qsTr("Custom crosshair")
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
            AimButton { text: qsTr("Browse presets"); onClicked: home.browse() }
            AimButton { primary: true; text: qsTr("Open editor"); onClicked: home.edit() }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        QuickDesigns { title: qsTr("Recently used"); designs: backend.recentPresets }
        QuickDesigns { title: qsTr("Favorites"); designs: backend.presets.filter(preset => preset.favorite) }
    }

    component QuickDesigns: Surface {
        id: list
        required property string title
        required property var designs
        Layout.fillWidth: true
        Layout.preferredWidth: 350
        implicitHeight: 120
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 10
            Heading { text: list.title; font.pixelSize: 14 }
            Caption {
                Layout.fillWidth: true
                visible: list.designs.length === 0
                text: qsTr("Applied or starred designs will appear here.")
                wrapMode: Text.Wrap
            }
            Repeater {
                model: list.designs.slice(0, 2)
                AimButton {
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: 30
                    navigation: true
                    selected: backend.activeId === modelData.id
                    text: modelData.name
                    onClicked: backend.applyPreset(modelData.id)
                }
            }
            Item { Layout.fillHeight: true }
        }
    }
}
