import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: editor
    objectName: "editorPage"
    signal saveAs()
    property int selected: 0
    property var marked: []
    readonly property var layers: backend.layers
    readonly property var selectedShape: layers[selected] || null
    readonly property int shapeKind: selectedShape?.shape ?? -1
    readonly property var shapes: [qsTr("Cross"), qsTr("T-shape"), qsTr("Circle"), qsTr("Dot"),
        qsTr("Chevron"), qsTr("Square"), qsTr("Line"), qsTr("Rectangle"), qsTr("Triangle"),
        qsTr("Diamond"), qsTr("Star"), qsTr("Hexagon"), qsTr("Arrow"), qsTr("Custom polygon")]
    spacing: 12

    onLayersChanged: {
        selected = Math.min(Math.max(0, selected), layers.length - 1)
        const valid = marked.filter(index => index < layers.length)
        if (valid.length !== marked.length)
            marked = valid
    }
    function toggleMarked(index) {
        marked = marked.includes(index) ? marked.filter(value => value !== index) : marked.concat([index])
    }
    function change(key, value) {
        if (selectedShape)
            backend.setLayer(selected, key, value)
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumWidth: 300
        spacing: 8
        AimPreview {
            id: preview
            objectName: "editorPreview"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 150
            profile: backend.profile
            interactive: true
            selected: editor.selected
            tool: tools.currentIndex
            backdrop: scenery.currentIndex
            customColor: backgroundHex.acceptableInput ? backgroundHex.text : "#eaf1ff"
            onLayerPicked: index => editor.selected = index
            onGestureStarted: backend.beginLayerGesture()
            onGestureFinished: backend.endLayerGesture()
            onTransformed: (index, mode, x, y) => backend.transformLayer(index, mode, x, y)
            onZoomed: multiplier => zoom = Math.max(0.35, Math.min(10, zoom * multiplier))
        }
        RowLayout {
            Layout.fillWidth: true
            ComboBox {
                id: tools
                Layout.preferredWidth: 115
                model: [qsTr("Move"), qsTr("Scale"), qsTr("Rotate")]
                Accessible.name: qsTr("Preview tool")
            }
            ComboBox {
                id: scenery
                Layout.preferredWidth: 115
                model: [qsTr("Grid"), qsTr("Dark"), qsTr("Landscape"), qsTr("Custom")]
                Accessible.name: qsTr("Preview background")
            }
            TextField {
                id: backgroundHex
                Layout.preferredWidth: 100
                visible: scenery.currentIndex === 3
                text: "#eaf1ff"
                Accessible.name: qsTr("Background HEX")
                maximumLength: 7
                validator: RegularExpressionValidator { regularExpression: /#[0-9A-Fa-f]{6}/ }
            }
            Item { Layout.fillWidth: true }
            AimButton { text: "−"; Accessible.name: qsTr("Zoom out"); onClicked: preview.zoomed(1 / 1.15) }
            Caption { visible: scenery.currentIndex !== 3; text: Math.round(preview.zoom * 100) + "%" }
            AimButton { text: "+"; Accessible.name: qsTr("Zoom in"); onClicked: preview.zoomed(1.15) }
            AimButton {
                text: "⊙"
                Accessible.name: qsTr("Center preview")
                onClicked: { preview.pan = Qt.point(0, 0); preview.zoom = 2.2 }
            }
        }
        Surface {
            Layout.fillWidth: true
            Layout.preferredHeight: 165
            Layout.minimumHeight: 130
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 4
                RowLayout {
                    Layout.fillWidth: true
                    Heading { text: qsTr("Layers"); Layout.fillWidth: true }
                    AimButton {
                        id: add
                        text: qsTr("Add shape")
                        primary: true
                        implicitHeight: 32
                        onClicked: shapesMenu.open()
                        Menu {
                            id: shapesMenu
                            y: add.height
                            Repeater {
                                model: editor.shapes
                                MenuItem {
                                    required property int index
                                    required property string modelData
                                    text: modelData
                                    onTriggered: {
                                        const result = backend.addLayer(index)
                                        if (result >= 0)
                                            editor.selected = result
                                    }
                                }
                            }
                        }
                    }
                }
                ListView {
                    id: layerList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: editor.layers
                    currentIndex: editor.selected
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar {}
                    delegate: RowLayout {
                        id: layerRow
                        required property int index
                        required property var modelData
                        width: ListView.view.width - 8
                        spacing: 2
                        CheckBox {
                            implicitHeight: 30
                            checked: editor.marked.includes(layerRow.index)
                            Accessible.name: qsTr("Mark layer for grouping")
                            onToggled: editor.toggleMarked(layerRow.index)
                        }
                        AimButton {
                            Layout.fillWidth: true
                            implicitHeight: 29
                            navigation: true
                            selected: layerRow.index === editor.selected
                            text: (layerRow.index + 1) + "   " + editor.shapes[layerRow.modelData.shape]
                                  + (layerRow.modelData.group ? "   ⤧" : "")
                            onClicked: editor.selected = layerRow.index
                        }
                        Rectangle {
                            Layout.preferredWidth: 13
                            Layout.preferredHeight: 13
                            radius: 3
                            color: layerRow.modelData.color
                            border.color: paletteUi.line
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    AimButton {
                        text: "↑"
                        implicitHeight: 29
                        Accessible.name: qsTr("Send layer backward")
                        enabled: editor.selected > 0
                        onClicked: { editor.marked = []; editor.selected = backend.moveLayer(editor.selected, -1) }
                    }
                    AimButton {
                        text: "↓"
                        implicitHeight: 29
                        Accessible.name: qsTr("Bring layer forward")
                        enabled: editor.selected >= 0 && editor.selected < editor.layers.length - 1
                        onClicked: { editor.marked = []; editor.selected = backend.moveLayer(editor.selected, 1) }
                    }
                    AimButton {
                        text: qsTr("Group")
                        implicitHeight: 29
                        enabled: editor.marked.length > 1
                        onClicked: { backend.groupLayers(editor.marked); editor.marked = [] }
                    }
                    AimButton {
                        text: qsTr("Ungroup")
                        implicitHeight: 29
                        enabled: !!editor.selectedShape && !!editor.selectedShape.group
                        onClicked: backend.ungroupLayer(editor.selected)
                    }
                    Item { Layout.fillWidth: true }
                    AimButton {
                        text: "⧉"
                        implicitHeight: 29
                        Accessible.name: qsTr("Duplicate layer")
                        enabled: !!editor.selectedShape
                        onClicked: {
                            const result = backend.duplicateLayer(editor.selected)
                            if (result >= 0) editor.selected = result
                        }
                    }
                    AimButton {
                        text: "×"
                        implicitHeight: 29
                        Accessible.name: qsTr("Delete layer")
                        enabled: !!editor.selectedShape
                        onClicked: { editor.marked = []; backend.deleteLayer(editor.selected) }
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            AimButton {
                Layout.fillWidth: true
                primary: true
                text: qsTr("Save as preset")
                onClicked: editor.saveAs()
            }
            AimButton {
                visible: backend.editingId !== ""
                text: qsTr("Update saved preset")
                onClicked: backend.updatePreset()
            }
        }
    }

    Surface {
        Layout.preferredWidth: 302
        Layout.fillHeight: true
        ScrollView {
            id: inspector
            anchors.fill: parent
            anchors.margins: 11
            clip: true
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ColumnLayout {
                width: inspector.availableWidth - 14
                spacing: 5
                Heading { text: qsTr("Layer properties") }
                Caption {
                    visible: !editor.selectedShape
                    text: qsTr("Add a shape to start editing.")
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                }
                ColumnLayout {
                    visible: !!editor.selectedShape
                    Layout.fillWidth: true
                    spacing: 4
                    ComboBox {
                        objectName: "shapeSelect"
                        Layout.fillWidth: true
                        model: editor.shapes
                        currentIndex: editor.selectedShape ? editor.selectedShape.shape : -1
                        Accessible.name: qsTr("Shape")
                        onActivated: index => editor.change("shape", index)
                    }
                    ColorEditor {
                        objectName: "crosshairColor"
                        Layout.fillWidth: true
                        label: qsTr("Layer color")
                        swatches: true
                        value: editor.selectedShape?.color || "#171717"
                        onEdited: hex => editor.change("color", hex)
                    }
                    Switch {
                        text: qsTr("Linear gradient")
                        checked: editor.selectedShape?.gradient || false
                        onToggled: editor.change("gradient", checked)
                    }
                    ColorEditor {
                        Layout.fillWidth: true
                        visible: editor.selectedShape?.gradient || false
                        label: qsTr("Gradient end")
                        value: editor.selectedShape?.color2 || "#6c9eff"
                        onEdited: hex => editor.change("color2", hex)
                    }
                    SliderRow {
                        Layout.fillWidth: true
                        visible: editor.selectedShape?.gradient || false
                        label: qsTr("Gradient angle")
                        from: 0; to: 359; unit: "°"
                        value: editor.selectedShape?.gradientAngle || 0
                        onEdited: next => editor.change("gradientAngle", next)
                    }
                    SliderRow {
                        Layout.fillWidth: true
                        label: qsTr("Opacity")
                        from: 0; to: 100; unit: "%"
                        value: editor.selectedShape?.opacity ?? 100
                        onEdited: next => editor.change("opacity", next)
                    }
                    Switch {
                        text: qsTr("Outline")
                        checked: editor.selectedShape?.outline || false
                        onToggled: editor.change("outline", checked)
                    }
                    ColorEditor {
                        Layout.fillWidth: true
                        visible: editor.selectedShape?.outline || false
                        label: qsTr("Outline color")
                        value: editor.selectedShape?.outlineColor || "#ffffff"
                        onEdited: hex => editor.change("outlineColor", hex)
                    }
                    SliderRow {
                        Layout.fillWidth: true
                        visible: editor.selectedShape?.outline || false
                        label: qsTr("Outline width")
                        from: 1; to: 12; unit: " px"
                        value: editor.selectedShape?.outlineWidth || 1
                        onEdited: next => editor.change("outlineWidth", next)
                    }
                    Heading { text: qsTr("Geometry"); Layout.topMargin: 7 }
                    Repeater {
                        model: [
                            { key: "width", label: qsTr("Width"), min: 1, max: 180, unit: " px" },
                            { key: "height", label: qsTr("Height"), min: 1, max: 180, unit: " px" },
                            { key: "length", label: qsTr("Line length"), min: 1, max: 90, unit: " px" },
                            { key: "thickness", label: qsTr("Thickness"), min: 1, max: 24, unit: " px" },
                            { key: "gap", label: qsTr("Gap"), min: 0, max: 60, unit: " px" },
                            { key: "x", label: "X", min: -180, max: 180, unit: " px" },
                            { key: "y", label: "Y", min: -180, max: 180, unit: " px" },
                            { key: "rotation", label: qsTr("Rotation"), min: 0, max: 359, unit: "°" }
                        ]
                        SliderRow {
                            required property var modelData
                            Layout.fillWidth: true
                            visible: {
                                switch (modelData.key) {
                                case "width":
                                case "height":
                                    return editor.shapeKind !== 6
                                case "length":
                                    return [0, 1, 6].includes(editor.shapeKind)
                                case "gap":
                                    return [0, 1, 4].includes(editor.shapeKind)
                                case "thickness":
                                    return editor.shapeKind !== 3
                                default:
                                    return true
                                }
                            }
                            label: modelData.label
                            from: modelData.min
                            to: modelData.max
                            unit: modelData.unit
                            value: editor.selectedShape?.[modelData.key] ?? modelData.min
                            onEdited: next => editor.change(modelData.key, next)
                        }
                    }
                    ColumnLayout {
                        visible: editor.selectedShape?.shape === 13
                        Layout.fillWidth: true
                        Caption {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            text: qsTr("Polygon vertices: x,y pairs separated by spaces. Coordinates range from −1 to 1.")
                        }
                        TextField {
                            id: vertices
                            Layout.fillWidth: true
                            text: editor.selectedShape?.points || ""
                            selectByMouse: true
                            maximumLength: 900
                            onAccepted: editor.change("points", text)
                        }
                        AimButton { text: qsTr("Apply vertices"); onClicked: editor.change("points", vertices.text) }
                    }
                    Switch {
                        text: qsTr("Center dot")
                        checked: editor.selectedShape?.centerDot || false
                        visible: editor.shapeKind !== 3
                        onToggled: editor.change("centerDot", checked)
                    }
                    Switch {
                        text: qsTr("Dynamic pulse")
                        checked: backend.profile.dynamic
                        onToggled: backend.setProfile("dynamic", checked)
                    }
                }
            }
        }
    }
}
