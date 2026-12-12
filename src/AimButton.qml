import QtQuick
import QtQuick.Controls

Button {
    id: control
    property bool primary: false
    property bool selected: false
    property bool navigation: false
    implicitHeight: 40
    leftPadding: 13
    rightPadding: 13
    topInset: 0
    bottomInset: 0
    leftInset: 0
    rightInset: 0
    hoverEnabled: true
    font.pixelSize: 13
    font.weight: Font.DemiBold
    contentItem: Text {
        text: control.text
        font: control.font
        color: control.primary ? paletteUi.ink : paletteUi.text
        opacity: control.enabled ? 1 : 0.45
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: control.navigation ? Text.AlignLeft : Text.AlignHCenter
        elide: Text.ElideRight
    }
    background: Rectangle {
        radius: paletteUi.radius
        border.color: control.activeFocus || (control.navigation && control.selected) ? paletteUi.accent
                      : control.navigation && !control.selected ? "transparent" : paletteUi.line
        color: control.primary ? (control.hovered ? Qt.lighter(paletteUi.primary, 1.18) : paletteUi.primary)
               : control.selected || control.down ? paletteUi.tint
               : control.hovered ? paletteUi.hover
               : control.navigation ? "transparent" : paletteUi.panel
        Behavior on color { ColorAnimation { duration: 130 } }
    }
}
