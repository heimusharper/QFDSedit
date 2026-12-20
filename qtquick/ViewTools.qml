import QtQuick
import QtQuick.Controls

Item {
    id: tools
    required property var pane
    required property real factor
    required property vector3d center
    required property bool software
    property string mode: "Orbit"
    property bool snap: false
    property var first: null
    property var last: null
    property int axis: -1
    property real delta: 0
    property point origin
    readonly property bool plan: mode === "Ruler" || mode === "Draw"
    readonly property bool ortho: software || pane.pitch === -90 || mode === "Move" || mode === "Resize"
    readonly property real scale: Math.min(width,height) * pane.zoom / 340
    readonly property real pixels: factor * scale
    readonly property real cy: Math.cos(pane.yaw*Math.PI/180)
    readonly property real sy: Math.sin(pane.yaw*Math.PI/180)
    readonly property real cp: Math.cos(pane.pitch*Math.PI/180)
    readonly property real sp: Math.sin(pane.pitch*Math.PI/180)
    readonly property var focusObject: {
        if (!pane.current || mode !== "Move") return null
        if (!Object.keys(pane.checks).length) return pane.selected
        return pane.objects.find(o => pane.checks[o.start]) || null
    }
    readonly property point pivot: {
        if (!focusObject) return Qt.point(0,0)
        const v = focusObject.target
        const x = v.x-pane.target.x, y = v.z-pane.target.y, z = -v.y-pane.target.z
        return Qt.point(width/2+(cy*x-sy*z)*scale, height/2-(cp*y+sp*(sy*x+cy*z))*scale)
    }
    readonly property var axes: [Qt.point(cy,-sp*sy),Qt.point(sy,sp*cy),Qt.point(0,-cp)]
    function clear() { resizeBox.cancel(); first = null; last = null; axis = -1; delta = 0 }
    function activate(name) {
        clear()
        mode = name
        if (plan && (pane.pitch !== -90 || pane.yaw !== 0))
            pane.topView()
        if ((mode === "Move" || mode === "Resize") && pane.pitch === -90) {
            pane.pitch = -32
            pane.yaw = 32
        }
    }
    function pan(dx,dy) {
        const k = ortho ? scale : height / (2 * Math.tan(21*Math.PI/180) * 490 * Math.max(1,height/width) / pane.zoom)
        pane.marked = -1
        pane.target = pane.target.plus(Qt.vector3d((-dx*cy+dy*sp*sy)/k,dy*cp/k,(dx*sy+dy*sp*cy)/k))
    }
    function meshAt(p) {
        if (!snap) return null
        return pane.meshes.find(m => p.x >= m.low.x && p.x <= m.high.x && p.y >= m.low.y && p.y <= m.high.y &&
            p.z >= m.low.z && p.z <= m.high.z) || null
    }
    function rounded(v, m, key) {
        if (!m) return Number(v.toFixed(5))
        const h = (m.high[key]-m.low[key])/m.cells[key]
        return h > 0 ? Number((m.low[key]+Math.round((v-m.low[key])/h)*h).toFixed(6)) : v
    }
    function world(x,y) {
        const p = {x:center.x+pane.target.x/factor+(x-width/2)/pixels,
                   y:center.y-pane.target.z/factor-(y-height/2)/pixels,z:pane.upper}
        const m = meshAt(p)
        return Qt.point(rounded(p.x,m,"x"),rounded(p.y,m,"y"))
    }
    function screen(p) {
        return !p ? Qt.point(0,0) : Qt.point(width/2+(p.x-center.x)*pixels-pane.target.x*scale,
                        height/2-(p.y-center.y)*pixels-pane.target.z*scale)
    }
    function start(x,y) {
        if (plan && factor > 0) first = last = world(x,y)
    }
    function update(x,y) { if (first) last = world(x,y) }
    function finish() {
        if (!first || !last || mode !== "Draw") return
        const a = first, b = last
        clear()
        if (a.x === b.x || a.y === b.y) return
        const z0 = pane.lower, z1 = pane.upper > z0 ? pane.upper : z0 + 1
        pane.drawBox([Math.min(a.x,b.x),Math.max(a.x,b.x),Math.min(a.y,b.y),Math.max(a.y,b.y),z0,z1])
    }
    function increment(index, dx, dy) {
        const d = axes[index], key = "xyz"[index]
        const raw = (dx*d.x + dy*d.y) / (pixels*(d.x*d.x+d.y*d.y))
        const anchor = focusObject.minimum
        const m = meshAt(anchor)
        const shift = m ? rounded(anchor[key]+raw,m,key)-anchor[key] : raw
        return Number(shift.toFixed(6))
    }

    Row {
        visible: tools.pane.toolsVisible !== false
        x: 14; y: -32; spacing: 4
        Repeater {
            model: ["Orbit","Pan","Move","Resize","Ruler","Draw","Snap","Check"]
            Rectangle {
                required property string modelData
                required property int index
                width: Math.min(71, (tools.width - 56)/8)
                height: 25; radius: 4
                color: tools.mode === modelData || (modelData === "Snap" && tools.snap)
                       ? "#147b76" : button.containsMouse ? "#3d5874" : "#263d55"
                Text {
                    anchors.centerIn: parent
                    width: parent.width-3; horizontalAlignment: Text.AlignHCenter
                    fontSizeMode: Text.HorizontalFit; minimumPixelSize: 8
                    text: [qsTr("Orbit"),qsTr("Pan"),qsTr("Move"),qsTr("Resize"),qsTr("Ruler"),qsTr("Draw"),qsTr("Snap"),qsTr("Check")][parent.index]
                    color: "#e5f5ff"; font.pixelSize: tools.width < 440 ? 10 : 12
                }
                MouseArea {
                    id: button
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        const name = parent.modelData
                        if (name === "Check") pane.checkOverlaps()
                        else if (name === "Snap") tools.snap = !tools.snap
                        else tools.activate(name)
                    }
                }
            }
        }
    }
    ResizeBox {
        id: resizeBox
        objectName: "resizeBox"
        anchors.fill: parent
        controller: tools
        record: tools.pane.resizeRecord
        visible: tools.pane.resizing
    }
    readonly property point a: screen(first)
    readonly property point b: screen(last)
    Item {
        anchors.fill: parent
        clip: true
        Rectangle {
            visible: tools.mode === "Draw" && !!tools.first
            x: Math.min(tools.a.x,tools.b.x); y: Math.min(tools.a.y,tools.b.y)
            width: Math.abs(tools.b.x-tools.a.x); height: Math.abs(tools.b.y-tools.a.y)
            color: "#4055ffbc"; border.color: "#55ffbc"; border.width: 2
        }
        Rectangle {
            visible: tools.mode === "Ruler" && !!tools.first
            x: tools.a.x; y: tools.a.y-1
            width: Math.hypot(tools.b.x-tools.a.x,tools.b.y-tools.a.y)
            height: 2; color: "#ffea70"
            transformOrigin: Item.Left
            rotation: Math.atan2(tools.b.y-tools.a.y,tools.b.x-tools.a.x)*180/Math.PI
        }
        Repeater {
            model: tools.first && tools.last ? [tools.a, tools.b] : []
            Rectangle {
                required property point modelData
                x: modelData.x-4; y: modelData.y-4
                width: 8; height: 8; radius: 4; color: "#ffe977"
            }
        }
        Item {
            visible: !!tools.focusObject
            x: tools.pivot.x
            y: tools.pivot.y
            Repeater {
                model: 3
                Item {
                    id: arm
                    required property int index
                    readonly property point vector: tools.axes[index]
                    readonly property real len: Math.hypot(vector.x,vector.y)
                    readonly property color ink: ["#ff806c","#55efb7","#70b6ff"][index]
                    visible: len > 0.12
                    rotation: Math.atan2(vector.y,vector.x)*180/Math.PI
                    Rectangle { y: -2; width: 67; height: 4; color: arm.ink }
                    Rectangle {
                        x: 55; y: -13; width: 26; height: 26; radius: 13
                        color: arm.ink; border.color: "#142132"
                        Text {
                            anchors.centerIn: parent
                            text: "XYZ"[arm.index]; color: "#12283d"; font.bold: true
                            rotation: -arm.rotation
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.OpenHandCursor
                            preventStealing: true
                            onPressed: function(m) {
                                tools.origin = mapToItem(tools,m.x,m.y)
                                tools.axis = arm.index
                                tools.delta = 0
                            }
                            onPositionChanged: function(m) {
                                if (!pressed || tools.axis !== arm.index || !tools.focusObject) return
                                const pt = mapToItem(tools,m.x,m.y)
                                tools.delta = tools.increment(arm.index,pt.x-tools.origin.x,pt.y-tools.origin.y)
                            }
                            onCanceled: tools.clear()
                            onReleased: {
                                if (tools.axis === arm.index && tools.delta && tools.focusObject) {
                                    const offset = [0,0,0]
                                    offset[arm.index] = tools.delta
                                    pane.shiftObjects(offset)
                                }
                                tools.clear()
                            }
                        }
                    }
                }
            }
            Rectangle { x:-5; y:-5; width:10; height:10; radius:5; color:"white" }
            Rectangle {
                visible: tools.axis >= 0
                x: tools.axis < 0 ? 0 : tools.delta*tools.pixels*tools.axes[tools.axis].x-7
                y: tools.axis < 0 ? 0 : tools.delta*tools.pixels*tools.axes[tools.axis].y-7
                width: 14; height: 14; radius: 7; color: "#ffea70"
            }
        }
    }
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: 6; radius: 5; height: 26
        color: "#e00d1a26"
        width: Math.min(parent.width - 10, note.implicitWidth + 22)
        visible: note.text.length > 0
        Text {
            id: note
            anchors.centerIn: parent
            width: parent.width - 12; elide: Text.ElideRight
            color: "#ffe977"; horizontalAlignment: Text.AlignHCenter
            text: {
                if (tools.mode === "Resize") return resizeBox.hint
                if (tools.axis >= 0) return "Δ" + "XYZ"[tools.axis] + "  " + tools.delta + " m"
                if (tools.first && tools.last) {
                    const x = Math.abs(tools.first.x-tools.last.x), y = Math.abs(tools.first.y-tools.last.y)
                    return tools.mode === "Draw" ? x.toFixed(3) + " × " + y.toFixed(3) + " m"
                                                 : "XY   " + Math.hypot(x,y).toFixed(3) + " m"
                }
                if (tools.snap && !pane.meshes.length) return qsTr("Snap needs MESH with IJK")
                if (tools.mode === "Move") return tools.focusObject ? qsTr("Drag X, Y or Z to move") : qsTr("Pick an object to move")
                if (tools.plan) return tools.mode === "Draw" ? qsTr("Drag a rectangle for OBST") : qsTr("Drag to measure in XY")
                return ""
            }
        }
    }
}
