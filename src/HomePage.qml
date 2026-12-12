import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: home
    required property var titles
    required property var descriptions
    required property var icons
    signal navigate(int page)

    contentWidth: availableWidth
    clip: true
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

    ColumnLayout {
        width: home.availableWidth - 12
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            DashboardCard {
                Layout.fillWidth: true
                Layout.preferredWidth: 560
                Layout.preferredHeight: 154
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 16
                    AimPreview {
                        Layout.fillHeight: true
                        Layout.preferredWidth: parent.width * 0.39
                        compact: true
                        backdrop: paletteUi.dark ? 1 : 0
                        profile: backend.profile
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Caption { text: qsTr("Active crosshair") }
                        Heading {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            font.pixelSize: 24
                            text: backend.activeName || qsTr("Custom crosshair")
                        }
                    }
                }
            }

            DashboardCard {
                Layout.fillWidth: true
                Layout.preferredWidth: 310
                Layout.preferredHeight: 154
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 8
                    Caption { text: qsTr("Overlay") }
                    RowLayout {
                        spacing: 8
                        Rectangle {
                            Layout.preferredWidth: 9
                            Layout.preferredHeight: 9
                            radius: width / 2
                            color: backend.overlayActive ? paletteUi.accent : paletteUi.muted
                        }
                        Heading {
                            text: backend.overlayActive ? qsTr("On") : qsTr("Off")
                            font.pixelSize: 24
                        }
                    }
                    Caption { text: "Ctrl+Shift+O"; font.family: "monospace" }
                    Item { Layout.fillHeight: true }
                }
            }
        }

        Heading { text: qsTr("Quick access"); font.pixelSize: 15 }
        GridLayout {
            id: navigation
            Layout.fillWidth: true
            columns: home.availableWidth >= 855 ? 3 : 2
            rowSpacing: 10
            columnSpacing: 12
            uniformCellWidths: true

            Repeater {
                model: home.titles.slice(1)
                AbstractButton {
                    id: tile
                    required property int index
                    required property string modelData
                    objectName: "homeNav" + (index + 1)
                    Layout.fillWidth: true
                    Layout.columnSpan: index === 4 ? 2 : 1
                    implicitHeight: 90
                    hoverEnabled: true
                    text: modelData
                    Accessible.description: home.descriptions[index + 1]
                    onClicked: home.navigate(index + 1)
                    background: DashboardCard {
                        highlighted: tile.hovered || tile.activeFocus || tile.down
                    }
                    contentItem: RowLayout {
                        spacing: 10
                        Rectangle {
                            Layout.preferredWidth: 39
                            Layout.preferredHeight: 39
                            radius: 10
                            color: paletteUi.tint
                            border.color: paletteUi.line
                            Text {
                                anchors.centerIn: parent
                                text: home.icons[tile.index + 1]
                                color: paletteUi.text
                                font.pixelSize: 19
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            Heading {
                                Layout.fillWidth: true
                                text: tile.text
                                elide: Text.ElideRight
                                font.pixelSize: 15
                            }
                            Caption {
                                Layout.fillWidth: true
                                text: home.descriptions[tile.index + 1]
                                wrapMode: Text.WordWrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                                font.pixelSize: 11
                            }
                        }
                        Caption {
                            text: "›"
                            font.pixelSize: 20
                        }
                    }
                    padding: 12
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            QuickDesigns { title: qsTr("Recently used"); designs: backend.recentPresets }
            QuickDesigns { title: qsTr("Favorites"); designs: backend.presets.filter(preset => preset.favorite) }
        }
    }

    component DashboardCard: Surface {
        id: card
        property bool highlighted: false
        border.color: highlighted ? paletteUi.accent : paletteUi.line
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: card.highlighted ? paletteUi.tint : paletteUi.cardTint }
            GradientStop { position: 1; color: paletteUi.panel }
        }
    }

    component QuickDesigns: DashboardCard {
        id: list
        required property string title
        required property var designs
        Layout.fillWidth: true
        Layout.preferredWidth: 350
        implicitHeight: 112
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
