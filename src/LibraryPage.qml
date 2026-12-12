import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: library
    property bool ownOnly: false
    property bool onlyFavorites: false
    readonly property var entries: backend.presets.filter(entry => entry.builtin !== ownOnly)
    readonly property var categories: Array.from(new Set(entries.map(entry => entry.category).filter(value => !!value))).sort()
    signal saveAs()
    signal edit()
    signal rename(string id, string name)
    signal categorize(string id, string category)
    signal remove(string id, string name)
    spacing: 10

    RowLayout {
        Layout.fillWidth: true
        TextField {
            id: search
            Layout.fillWidth: true
            placeholderText: qsTr("Search designs")
        }
        ComboBox {
            id: category
            visible: library.ownOnly
            Layout.preferredWidth: 187
            model: [qsTr("All categories")].concat(library.categories)
            Accessible.name: qsTr("Filter by category")
        }
        AimButton {
            text: library.onlyFavorites ? "★" : "☆"
            selected: library.onlyFavorites
            Accessible.name: qsTr("Show favorites only")
            onClicked: library.onlyFavorites = !library.onlyFavorites
        }
        AimButton { visible: library.ownOnly; text: qsTr("Import"); onClicked: backend.chooseImport() }
        AimButton { visible: library.ownOnly; text: qsTr("Save current"); primary: true; onClicked: library.saveAs() }
    }
    Caption {
        visible: grid.count === 0
        text: qsTr("No designs match these filters.")
    }
    GridView {
        id: grid
        objectName: library.ownOnly ? "savedDesignGrid" : "builtInDesignGrid"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        cellWidth: width / Math.max(2, Math.floor(width / 252))
        cellHeight: 195
        model: library.entries.filter(entry =>
            (!library.onlyFavorites || entry.favorite)
            && (category.currentIndex <= 0 || entry.category === category.currentText)
            && (entry.name + " " + (entry.category || "")).toLocaleLowerCase().includes(search.text.trim().toLocaleLowerCase()))
        ScrollBar.vertical: ScrollBar {}
        delegate: Item {
            id: tile
            required property var modelData
            width: GridView.view.cellWidth
            height: GridView.view.cellHeight
            Surface {
                anchors.fill: parent
                anchors.rightMargin: 9
                anchors.bottomMargin: 9
                border.color: backend.activeId === tile.modelData.id ? paletteUi.accent : paletteUi.line
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 9
                    spacing: 5
                    AimPreview {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        profile: tile.modelData.profile
                        compact: true
                        motion: false
                        zoom: 1.15
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Heading {
                                Layout.fillWidth: true
                                text: tile.modelData.name
                                elide: Text.ElideRight
                            }
                            Caption {
                                Layout.fillWidth: true
                                text: tile.modelData.category || (tile.modelData.builtin ? qsTr("Built-in") : qsTr("Uncategorized"))
                                elide: Text.ElideRight
                                font.pixelSize: 11
                            }
                        }
                        AimButton {
                            text: tile.modelData.favorite ? "★" : "☆"
                            Accessible.name: qsTr("Toggle favorite")
                            implicitHeight: 30
                            selected: tile.modelData.favorite
                            onClicked: backend.toggleFavorite(tile.modelData.id)
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        AimButton {
                            text: qsTr("Apply")
                            primary: true
                            implicitHeight: 32
                            onClicked: backend.applyPreset(tile.modelData.id)
                        }
                        AimButton {
                            text: qsTr("Edit")
                            implicitHeight: 32
                            onClicked: {
                                backend.applyPreset(tile.modelData.id)
                                library.edit()
                            }
                        }
                        Item { Layout.fillWidth: true }
                        AimButton {
                            id: more
                            text: "⋯"
                            Accessible.name: qsTr("Preset actions")
                            implicitHeight: 32
                            onClicked: options.open()
                            Menu {
                                id: options
                                y: more.height
                                MenuItem { text: qsTr("Duplicate"); onTriggered: backend.duplicatePreset(tile.modelData.id) }
                                MenuItem { text: qsTr("Export JSON"); onTriggered: backend.chooseExport(tile.modelData.id) }
                                MenuItem {
                                    text: qsTr("Set category")
                                    visible: !tile.modelData.builtin
                                    height: visible ? implicitHeight : 0
                                    onTriggered: library.categorize(tile.modelData.id, tile.modelData.category || "")
                                }
                                MenuItem {
                                    text: qsTr("Rename")
                                    visible: !tile.modelData.builtin
                                    height: visible ? implicitHeight : 0
                                    onTriggered: library.rename(tile.modelData.id, tile.modelData.name)
                                }
                                MenuItem {
                                    text: qsTr("Delete")
                                    visible: !tile.modelData.builtin
                                    height: visible ? implicitHeight : 0
                                    onTriggered: library.remove(tile.modelData.id, tile.modelData.name)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
