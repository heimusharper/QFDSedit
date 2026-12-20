import QtQuick
import QtTest
import ".."

Item {
    width: 720; height: 600
    QtObject {
        id: scene
        property bool current: true
        property real yaw: 34
        property real pitch: -26
        property real zoom: 1
        property vector3d target: Qt.vector3d(0,0,0)
        property bool resizing: controls.mode === "Resize"
        property var resizeRecord
        property var meshes: [{low:{x:-2,y:-2,z:-2},high:{x:2,y:2,z:2},cells:{x:8,y:8,z:8}}]
        signal resizeFace(var record, int index, string value)
    }
    ViewTools {
        id: controls
        anchors.fill: parent
        anchors.topMargin: 50
        pane: scene
        software: true
        factor: 50
        center: Qt.vector3d(0,0,0)
    }
    SignalSpy { id: edits; target: scene; signalName: "resizeFace" }
    TestCase {
        name: "ResizeFaces"
        when: windowShown
        property var box
        function init() {
            controls.activate("Resize")
            controls.snap = true
            scene.resizeRecord = {kind:"OBST", key:"XB", values:["-1","1D0","-1","1","-1","1"]}
            box = findChild(controls,"resizeBox")
            verify(box.ready)
            edits.clear()
        }
        function pull(i, delta, escape=false) {
            const p = box.handle(i), dir = controls.axes[i >> 1]
            const x = p.x + delta*dir.x*controls.pixels
            const y = p.y + delta*dir.y*controls.pixels
            mousePress(box,p.x,p.y)
            mouseMove(box,x,y)
            compare(edits.count,0)
            if (escape) keyClick(Qt.Key_Escape)
            mouseRelease(box,x,y)
        }
        function test_axes() {
            for (let i=0;i<6;i++) {
                edits.clear()
                pull(i,i%2 ? 0.41 : -0.41)
                compare(edits.count,1)
                compare(edits.signalArguments[0][1],i)
                compare(edits.signalArguments[0][2],i%2 ? "1.5" : "-1.5")
            }
        }
        function test_cancel() {
            pull(1,-2.5)
            compare(edits.count,0)
            pull(1,0.5,true)
            compare(edits.count,0)
        }
        function test_outsideMesh() {
            pull(1,1.31)
            compare(edits.count,1)
            verify(Math.abs(Number(edits.signalArguments[0][2])-2.31)<0.02)
        }
        function test_flatVent() {
            scene.resizeRecord = {kind:"VENT", key:"XB", values:["-1","1","-1","1","0","0"]}
            pull(5,0.4)
            compare(edits.count,0)
            pull(0,0.4)
            compare(edits.count,1)
        }
    }
}
