import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: editor
    property string label
    property color value: "#ffffff"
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
    RowLayout {
        Layout.fillWidth: true
        Rectangle {
            Layout.preferredWidth: 22
            Layout.preferredHeight: 22
            color: editor.value
            radius: Math.min(4, paletteUi.radius)
            border.color: paletteUi.line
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
        model: ["R", "G", "B"]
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
}
