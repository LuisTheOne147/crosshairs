import QtQuick
import Crosshairs

Surface {
    id: stage
    property var profile
    property bool motion: true
    property bool compact: false
    property bool interactive: false
    property int selected: -1
    property int tool: 0
    property int backdrop: 0
    property color customColor: "#eaf1ff"
    property real zoom: 2.2
    property point pan: Qt.point(0, 0)
    signal layerPicked(int index)
    signal transformed(int index, int mode, real x, real y)
    signal gestureStarted()
    signal gestureFinished()
    signal zoomed(real multiplier)
    readonly property real displayZoom: interactive ? zoom : Math.min(zoom, Math.min(width, height) / 115)
    radius: paletteUi.radius
    clip: true
    color: ["#f5f7fb", "#202634", "#c5d5c2", customColor][backdrop]
    border.color: backdrop === 1 ? "#363f52" : paletteUi.line

    Item {
        anchors.fill: parent
        anchors.margins: 1
        visible: stage.backdrop < 2
        Repeater {
            model: stage.compact ? 0 : Math.ceil(stage.width / 28) + 1
            Rectangle {
                required property int index
                x: Math.floor(parent.width / 2) % 28 + index * 28
                width: 1
                height: parent.height
                color: stage.backdrop === 1 ? "#2a3241" : "#e8ecf3"
            }
        }
        Repeater {
            model: stage.compact ? 0 : Math.ceil(stage.height / 28) + 1
            Rectangle {
                required property int index
                y: Math.floor(parent.height / 2) % 28 + index * 28
                width: parent.width
                height: 1
                color: stage.backdrop === 1 ? "#2a3241" : "#e8ecf3"
            }
        }
    }
    Rectangle {
        visible: stage.backdrop === 2
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: "#b8d7e9" }
            GradientStop { position: 0.55; color: "#e6ede7" }
            GradientStop { position: 1; color: "#567761" }
        }
    }
    Rectangle {
        x: (parent.width - width) / 2 + stage.pan.x
        y: (parent.height - height) / 2 + stage.pan.y
        width: Math.min(stage.height, stage.width) * (stage.compact ? 0.74 : 0.62)
        height: width
        radius: width / 2
        color: "transparent"
        border.color: stage.backdrop === 1 ? "#45526a" : "#d7deeb"
    }
    Reticle {
        id: reticle
        anchors.fill: parent
        profile: stage.profile || ({})
        zoom: stage.displayZoom
        pan: stage.pan
        selectedLayer: stage.interactive ? stage.selected : -1
        animated: stage.motion && stage.visible && stage.Window.window !== null && stage.Window.window.active
    }
    Rectangle {
        visible: !stage.compact
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: 13
        radius: 5
        color: "#ffffff"
        border.color: "#e5e5e7"
        width: liveLabel.implicitWidth + 18
        height: 24
        Text {
            id: liveLabel
            anchors.centerIn: parent
            text: qsTr("●   LIVE PREVIEW")
            color: "#364661"
            font.pixelSize: 10
            font.letterSpacing: 1
            font.weight: Font.Bold
        }
    }
    MouseArea {
        id: pointer
        anchors.fill: parent
        enabled: stage.interactive
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton
        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.ArrowCursor
        property point previous: Qt.point(0, 0)
        property bool panning: false
        property int activeLayer: -1
        onPressed: mouse => {
            previous = Qt.point(mouse.x, mouse.y)
            panning = mouse.button === Qt.MiddleButton
            if (panning)
                return
            const hit = reticle.hitLayer(previous)
            if (hit >= 0)
                stage.layerPicked(hit)
            activeLayer = hit >= 0 ? hit : stage.tool === 0 ? -1 : stage.selected
            if (activeLayer >= 0)
                stage.gestureStarted()
        }
        onPositionChanged: mouse => {
            if (!pressed)
                return
            const dx = mouse.x - previous.x
            const dy = mouse.y - previous.y
            if (panning) {
                stage.pan = Qt.point(stage.pan.x + dx, stage.pan.y + dy)
            } else if (activeLayer >= 0) {
                const center = reticle.layerCenter(activeLayer)
                if (stage.tool === 0) {
                    stage.transformed(activeLayer, 0, dx / stage.displayZoom, dy / stage.displayZoom)
                } else if (stage.tool === 1) {
                    const start = Math.max(5, Math.hypot(previous.x - center.x, previous.y - center.y))
                    const finish = Math.max(5, Math.hypot(mouse.x - center.x, mouse.y - center.y))
                    stage.transformed(activeLayer, 1, finish / start, 0)
                } else {
                    const start = Math.atan2(previous.y - center.y, previous.x - center.x)
                    const finish = Math.atan2(mouse.y - center.y, mouse.x - center.x)
                    stage.transformed(activeLayer, 2, (finish - start) * 180 / Math.PI, 0)
                }
            }
            previous = Qt.point(mouse.x, mouse.y)
        }
        onReleased: {
            if (activeLayer >= 0) stage.gestureFinished()
            activeLayer = -1
        }
        onCanceled: {
            if (activeLayer >= 0) stage.gestureFinished()
            activeLayer = -1
        }
        onWheel: wheel => stage.zoomed(wheel.angleDelta.y > 0 ? 1.15 : 1 / 1.15)
    }
}
