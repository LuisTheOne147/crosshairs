import QtQuick
import Crossharis

Rectangle {
    id: stage
    property var profile
    property bool motion: true
    property bool compact: false
    property real zoom: 2.2
    clip: true
    radius: paletteUi.radius
    color: "#101222"
    border.color: "#30304c"
    gradient: Gradient {
        GradientStop { position: 0; color: "#191a31" }
        GradientStop { position: 1; color: "#0d0f1b" }
    }

    Item {
        anchors.fill: parent
        anchors.margins: 1
        Repeater {
            model: Math.ceil(stage.width / 32) + 1
            Rectangle {
                required property int index
                x: Math.floor(parent.width / 2) % 32 + index * 32
                width: 1
                height: parent.height
                color: "#252740"
            }
        }
        Repeater {
            model: Math.ceil(stage.height / 32) + 1
            Rectangle {
                required property int index
                y: Math.floor(parent.height / 2) % 32 + index * 32
                width: parent.width
                height: 1
                color: "#252740"
            }
        }
    }
    Rectangle {
        anchors.centerIn: parent
        width: Math.min(stage.height, stage.width) * 0.66
        height: width
        radius: width / 2
        color: "transparent"
        border.color: "#373656"
        Rectangle {
            anchors.centerIn: parent
            width: parent.width * 0.67
            height: width
            radius: width / 2
            color: "transparent"
            border.color: "#34334f"
        }
    }
    Reticle {
        anchors.fill: parent
        profile: stage.profile || ({})
        zoom: Math.min(stage.zoom, Math.min(width, height) / 115)
        animated: stage.motion && stage.visible && stage.Window.window !== null
                  && stage.Window.window.active
    }
    Text {
        visible: !stage.compact
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: 18
        text: qsTr("●   LIVE PREVIEW")
        color: "#c5b8fa"
        font.pixelSize: 11
        font.letterSpacing: 1.5
        font.weight: Font.Bold
    }
    Text {
        visible: !stage.compact
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.margins: 18
        text: "X  0  /  Y  0"
        color: "#9b97b9"
        font.family: "monospace"
        font.pixelSize: 11
    }
}
