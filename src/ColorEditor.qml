import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ColumnLayout {
    id: editor
    property string label
    property color value: "#ffffff"
    property bool swatches: false
    property bool showChannels: true
    signal edited(string hex)
    spacing: 3
    function componentHex(number) {
        return ("0" + Math.round(number).toString(16)).slice(-2)
    }
    function setChannel(index, value) {
        const channels = [editor.value.r * 255, editor.value.g * 255, editor.value.b * 255]
        channels[index] = value
        editor.edited("#" + channels.map(componentHex).join(""))
    }
    ColorDialog {
        id: picker
        objectName: editor.objectName + "Picker"
        property color originalColor: "#ffffff"
        title: editor.label
        onAccepted: {
            editor.edited(selectedColor.toString())
            Qt.callLater(() => showPicker.forceActiveFocus())
        }
        onRejected: {
            editor.edited(originalColor.toString())
            Qt.callLater(() => showPicker.forceActiveFocus())
        }
        onSelectedColorChanged: if (visible) editor.edited(selectedColor.toString())
    }
    RowLayout {
        Layout.fillWidth: true
        AimButton {
            id: showPicker
            objectName: editor.objectName + "Pick"
            Layout.preferredWidth: 34
            implicitHeight: 32
            Accessible.name: qsTr("Open color picker")
            contentItem: Rectangle {
                color: editor.value
                radius: 5
                border.color: paletteUi.line
            }
            leftPadding: 5
            rightPadding: 5
            topPadding: 5
            bottomPadding: 5
            onClicked: {
                picker.originalColor = editor.value
                picker.selectedColor = editor.value
                picker.open()
            }
        }
        Caption { text: editor.label; color: paletteUi.text; Layout.fillWidth: true }
        TextField {
            objectName: editor.objectName + "Hex"
            Layout.preferredWidth: 112
            Accessible.name: editor.label + " (HEX)"
            text: editor.value.toString().toUpperCase()
            maximumLength: 7
            validator: RegularExpressionValidator { regularExpression: /#?[0-9A-Fa-f]{6}/ }
            onTextEdited: {
                if (acceptableInput)
                    editor.edited(text.charAt(0) === "#" ? text : "#" + text)
            }
            onActiveFocusChanged: {
                if (!activeFocus)
                    text = Qt.binding(() => editor.value.toString().toUpperCase())
            }
        }
    }
    Repeater {
        model: editor.showChannels ? ["R", "G", "B"] : []
        SliderRow {
            required property int index
            required property string modelData
            Layout.fillWidth: true
            labelWidth: 26
            label: modelData
            from: 0
            to: 255
            value: Math.round([editor.value.r, editor.value.g, editor.value.b][index] * 255)
            onEdited: newValue => editor.setChannel(index, newValue)
        }
    }
    Flow {
        Layout.fillWidth: true
        visible: editor.swatches
        spacing: 5
        AimButton {
            text: "+"
            implicitHeight: 27
            Accessible.name: qsTr("Save color")
            onClicked: backend.saveColor(editor.value.toString())
        }
        Repeater {
            model: editor.swatches ? backend.settings.colors : []
            AimButton {
                id: swatch
                required property string modelData
                implicitWidth: 28
                implicitHeight: 27
                Accessible.name: modelData
                contentItem: Rectangle { radius: 4; color: swatch.modelData; border.color: paletteUi.line }
                leftPadding: 4
                rightPadding: 4
                topPadding: 4
                bottomPadding: 4
                onClicked: editor.edited(modelData)
                onPressAndHold: backend.removeColor(modelData)
            }
        }
    }
}
