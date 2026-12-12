import QtQuick
import QtQuick3D
import FDSEdit

Rectangle {
    id: pane
    required property var document
    color: "#142132"
    clip: true
    property real yaw: 34
    property real pitch: -26
    property real zoom: 1
    readonly property int count: parser.scene.count || 0
    readonly property int skipped: parser.scene.skipped || 0
    readonly property vector3d span: parser.scene.span || Qt.vector3d(0, 0, 0)

    FdsScene {
        id: parser
        Component.onCompleted: attach(pane.document)
    }

    View3D {
        id: viewport
        anchors.fill: parent
        anchors.topMargin: 48
        anchors.bottomMargin: 54
        environment: SceneEnvironment {
            antialiasingMode: SceneEnvironment.MSAA
            antialiasingQuality: SceneEnvironment.High
        }
        Node {
            eulerRotation.y: pane.yaw
            Node {
                eulerRotation.x: pane.pitch
                PerspectiveCamera {
                    z: 490 * Math.max(1, viewport.height / Math.max(1, viewport.width)) / pane.zoom
                    fieldOfView: 42
                    clipNear: 0.1
                    clipFar: 50000
                }
            }
        }
        DirectionalLight {
            eulerRotation: Qt.vector3d(-50, -30, 0)
            ambientColor: "#888e9a"
            brightness: 1.15
        }
        DirectionalLight {
            eulerRotation: Qt.vector3d(-20, 130, 0)
            brightness: 0.48
        }
        Repeater3D {
            model: parser.scene.parts || []
            delegate: Model {
                id: part
                required property var modelData
                position: modelData.pos
                scale: modelData.scale
                source: modelData.sphere ? "#Sphere" : "#Cube"
                materials: PrincipledMaterial {
                    baseColor: part.modelData.tint
                    roughness: 0.85
                }
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        property point previous
        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        onPressed: function(mouse) { previous = Qt.point(mouse.x, mouse.y) }
        onPositionChanged: function(mouse) {
            if (!pressed)
                return
            pane.yaw -= (mouse.x - previous.x) * 0.45
            pane.pitch = Math.max(-89, Math.min(89, pane.pitch - (mouse.y - previous.y) * 0.45))
            previous = Qt.point(mouse.x, mouse.y)
        }
        onWheel: function(wheel) {
            pane.zoom = Math.max(0.25, Math.min(12, pane.zoom * Math.pow(1.15, wheel.angleDelta.y / 120)))
        }
        onDoubleClicked: pane.reset()
    }
    function reset() {
        yaw = 34
        pitch = -26
        zoom = 1
    }

    Text {
        x: 18
        y: 17
        text: "3D   /   " + pane.count + qsTr(" objects")
        font.bold: true
        color: "#eff6ff"
    }
    Rectangle {
        anchors.right: parent.right
        anchors.rightMargin: 14
        y: 10
        radius: 5
        width: 86
        height: 30
        color: resetMouse.containsMouse ? "#395672" : "#263d55"
        Text { anchors.centerIn: parent; text: qsTr("Reset view"); color: "white" }
        MouseArea {
            id: resetMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: pane.reset()
        }
    }
    Text {
        anchors.centerIn: parent
        visible: !pane.count
        color: "#b7cde3"
        horizontalAlignment: Text.AlignHCenter
        text: qsTr("Add geometry to preview it here\n\nMESH   OBST   VENT   HOLE   DEVC")
    }
    Column {
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 14
        x: 16
        spacing: 5
        Text {
            text: pane.skipped ? qsTr("Incomplete or skipped: ") + pane.skipped
                               : "X " + Number(pane.span.x.toPrecision(4)) + "   Y " + Number(pane.span.y.toPrecision(4))
                                 + "   Z " + Number(pane.span.z.toPrecision(4)) + "  m"
            color: pane.skipped ? "#ffc456" : "#c2d7ea"
        }
        Text {
            text: qsTr("Drag to orbit   ·   Scroll to zoom")
            color: "#91aac3"
        }
    }
}
