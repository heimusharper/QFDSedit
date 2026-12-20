import QtQuick

Item {
    id: box
    required property var controller
    required property var record
    readonly property var pane: controller.pane
    readonly property var bounds: record && record.key === "XB"
        ? Array.from(record.values, v => Number(v.replace(/[Dd]/,"e"))) : []
    readonly property bool ready: visible && bounds.length === 6 && pane.current
    property int face: -1
    property point origin
    property real value: 0
    property bool invalid: false
    property bool snapped: false
    readonly property var preview: {
        const a = bounds.slice()
        if (face >= 0 && !invalid) a[face] = value
        return a
    }
    readonly property string hint: {
        if (!ready) return qsTr("Select one XB object with a plain click")
        if (invalid) return qsTr("Faces cannot cross · Release to cancel")
        const size = [0,2,4].map(i => Number((preview[i+1]-preview[i]).toFixed(6))).join(" × ")
        if (face < 0) return qsTr("Drag a face") + "   ·   " + size + " m"
        return "XYZ"[face >> 1] + (face%2 ? "+ " : "− ") + value + " m   ·   " + size + " m"
                + (controller.snap ? (snapped ? "   ·   MESH" : qsTr("   ·   No mesh")) : "")
    }
    clip: true
    onRecordChanged: cancel()
    onVisibleChanged: cancel()
    function cancel() { face = -1; invalid = false; snapped = false }
    Shortcut { sequence: "Escape"; enabled: box.face >= 0; onActivated: box.cancel() }
    function project(x,y,z) {
        const t = controller, c = t.center, p = pane.target
        const u = (x-c.x)*t.factor-p.x, v = (z-c.z)*t.factor-p.y, w = (c.y-y)*t.factor-p.z
        return Qt.point(width/2+(t.cy*u-t.sy*w)*t.scale,
                        height/2-(t.cp*v+t.sp*(t.sy*u+t.cy*w))*t.scale)
    }
    function midpoint(a) { return [0,2,4].map(i => (a[i]+a[i+1])/2) }
    function anchor(i) {
        if (!ready) return Qt.point(0,0)
        const p = midpoint(preview)
        p[i>>1] = preview[i]
        return project(p[0],p[1],p[2])
    }
    function handle(i) {
        const p = anchor(i), d = controller.axes[i>>1]
        const r = (i%2 ? 43 : -43)/Math.max(0.1,Math.hypot(d.x,d.y))
        return Qt.point(p.x+r*d.x,p.y+r*d.y)
    }
    function update(pt) {
        if (!ready || face < 0) return
        const t = controller, axis = face>>1, d = t.axes[axis]
        const dx = pt.x-origin.x, dy = pt.y-origin.y
        if (Math.hypot(dx,dy) < 3) {
            value = bounds[face]; invalid = snapped = false
            return
        }
        const raw = bounds[face]+(dx*d.x+dy*d.y)/(t.pixels*(d.x*d.x+d.y*d.y))
        const p = midpoint(bounds)
        p[axis] = raw
        const m = t.meshAt({x:p[0],y:p[1],z:p[2]})
        snapped = !!m
        value = t.rounded(raw,m,"xyz"[axis])
        invalid = !isFinite(value) || (face%2 ? value <= bounds[face-1] : value >= bounds[face+1])
    }
    function commit() {
        const i = face, v = value, r = record
        const apply = ready && i >= 0 && !invalid && v !== bounds[i]
        cancel()
        if (apply) pane.resizeFace(r,i,String(v))
    }
    readonly property var corners: {
        const a = preview, out = []
        if (ready) for (let i=0;i<8;i++)
            out.push(project(a[i&1],a[2+((i>>1)&1)],a[4+(i>>2)]))
        return out
    }
    Canvas {
        id: outline
        anchors.fill: parent
        visible: box.ready
        Connections { target: box; function onCornersChanged() { outline.requestPaint() } }
        onVisibleChanged: requestPaint()
        onPaint: {
            const c = getContext("2d"), p = box.corners
            c.clearRect(0,0,width,height)
            if (p.length !== 8) return
            c.beginPath()
            for (let i=0;i<8;i++) for (let bit=1;bit<=4;bit*=2) {
                if (i & bit) continue
                c.moveTo(p[i].x,p[i].y)
                c.lineTo(p[i|bit].x,p[i|bit].y)
            }
            c.strokeStyle = "#99091625"; c.lineWidth = 4; c.stroke()
            c.strokeStyle = "#ffe976"; c.lineWidth = 1.6; c.stroke()
        }
    }
    Repeater {
        model: box.ready ? 6 : 0
        Item {
            id: grip
            required property int index
            readonly property int axis: index >> 1
            readonly property point a: box.anchor(index)
            readonly property point b: box.handle(index)
            readonly property point dir: box.controller.axes[axis]
            readonly property color ink: ["#ff9078","#55efb7","#7bc4ff"][axis]
            visible: Math.hypot(dir.x,dir.y) > 0.13 &&
                     !(box.record.kind === "VENT" && box.bounds[2*axis] === box.bounds[2*axis+1])
            z: box.face === index ? 1 : 0
            Rectangle {
                x: grip.a.x; y: grip.a.y-1
                width: 43; height: 2; color: grip.ink
                transformOrigin: Item.Left
                rotation: Math.atan2(grip.b.y-grip.a.y,grip.b.x-grip.a.x)*180/Math.PI
            }
            Rectangle {
                x: grip.b.x-15; y: grip.b.y-12; width: 30; height: 24; radius: 6
                color: drag.pressed ? "#ffe976" : grip.ink
                border.color: drag.containsMouse ? "white" : "#132339"
                Text {
                    anchors.centerIn: parent
                    text: "XYZ"[grip.axis] + (grip.index%2 ? "+" : "−")
                    font.bold: true; color: "#102034"
                }
                MouseArea {
                    id: drag
                    anchors.fill: parent
                    hoverEnabled: true
                    preventStealing: true
                    cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                    onPressed: m => {
                        box.origin = mapToItem(box,m.x,m.y)
                        box.value = box.bounds[grip.index]
                        box.face = grip.index
                    }
                    onPositionChanged: m => {
                        if (pressed && box.face === grip.index) box.update(mapToItem(box,m.x,m.y))
                    }
                    onReleased: box.commit()
                    onCanceled: box.cancel()
                }
            }
        }
    }
}
