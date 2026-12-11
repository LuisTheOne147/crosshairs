import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: row
    property string label
    property string unit: ""
    property int labelWidth: 111
    property alias from: slider.from
    property alias to: slider.to
    property alias value: slider.value
    signal edited(real newValue)
    spacing: 10
    Caption {
        text: row.label
        Layout.preferredWidth: row.labelWidth
        wrapMode: Text.Wrap
    }
    Slider {
        id: slider
        Layout.fillWidth: true
        implicitHeight: 29
        stepSize: 1
        Accessible.name: row.label
        onMoved: row.edited(value)
        background: Rectangle {
            x: slider.leftPadding
            y: slider.topPadding + (slider.availableHeight - height) / 2
            width: slider.availableWidth
            height: 4
            radius: 2
            color: paletteUi.line
            Rectangle {
                width: slider.position * parent.width
                height: parent.height
                radius: 2
                color: paletteUi.accent
                x: slider.mirrored ? parent.width - width : 0
            }
        }
        handle: Rectangle {
            x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
            y: slider.topPadding + (slider.availableHeight - height) / 2
            width: 13
            height: 13
            radius: 7
            color: paletteUi.accent
            border.width: slider.activeFocus || slider.pressed ? 2 : 0
            border.color: paletteUi.text
        }
    }
    Caption {
        Layout.preferredWidth: 51
        horizontalAlignment: Text.AlignRight
        font.family: "monospace"
        color: paletteUi.text
        text: Number(slider.value).toLocaleString(Qt.locale(translator.language), 'f', 0) + row.unit
    }
}
