import QtQuick
import QtQuick3D
import QtQuick.Controls
import FDSEdit

Rectangle {
    id: pane
    required property bool toolsVisible
    required property url viewUrl
    property var pendingView: ({})
    function storeView() {
        if (!viewUrl.toString().length) return
        prefs.saveView(viewUrl,{yaw,pitch,zoom,x:target.x,y:target.y,z:target.z,
            layerMask,roof,exterior,grid,low:isFinite(cutLow)?cutLow:"",high:isFinite(cutHigh)?cutHigh:""})
    }
    function restoreView() {
        const s=pendingView
        if (!current || s.zoom === undefined) return
        pendingView = ({})
        yaw=s.yaw; pitch=s.pitch; zoom=s.zoom
        target=Qt.vector3d(s.x,s.y,s.z)
        layerMask=s.layerMask; roof=s.roof; exterior=s.exterior; grid=s.grid
        cuts = [s.low==="" ? -Infinity : Number(s.low), s.high==="" ? Infinity : Number(s.high)]
        floorBox.currentIndex=isFinite(cutLow) || isFinite(cutHigh) ? -1 : 0
    }
    required property var document
    required property int cursor
    property int layerMask: 31
    signal picked(int start, int end)
    required property var checks
    signal toggleEntry(var entry)
    function pickPart(part, modifiers) {
        if (!part || part.kind === "GRID") return
        if (modifiers & Qt.ControlModifier) toggleEntry(part)
        else picked(part.start, part.end)
    }
    readonly property bool resizing: tools.mode === "Resize"
    required property var resizeRecord
    signal resizeFace(var record, int index, string value)
    signal drawBox(var bounds)
    signal shiftObjects(var offset)
    signal highlightPair(var a, var b)
    property var inspectedPair: null
    property var focusedIssue: null
    property var diagnosticColors: ({})
    function highlightDiagnostic(entry) {
        const colors = {}
        if (entry.start >= 0) colors[entry.start] = 2
        for (const pos of entry.related) colors[pos] = 2
        focusedIssue = entry
        diagnosticColors = colors
    }
    readonly property var displayChecks: {
        if (Object.keys(diagnosticColors).length) return diagnosticColors
        if (!inspectedPair) return checks
        const colors = {}
        colors[inspectedPair[0]] = 1
        colors[inspectedPair[1]] = 2
        return colors
    }
    function endInspection() {
        clearChecks()
        inspectedPair = null
        reset()
    }
    onChecksChanged: {
        diagnosticColors = ({})
        if (inspectedPair && (!checks[inspectedPair[0]] || !checks[inspectedPair[1]]))
            inspectedPair = null
    }
    function checkOverlaps() {
        if (parser.current) overlaps.open()
    }
    function tool(name) { tools.activate(name) }
    Intersections {
        id: overlaps
        objectName: "overlaps"
        parent: Overlay.overlay
        parser: parser
        objects: pane.objects
        onShowPair: (a,b) => {
            tools.activate("Orbit")
            pane.reset()
            pane.locate(a)
            pane.highlightPair(a,b)
            pane.inspectedPair = [a.start, b.start]
            pane.pitch = -32
            pane.yaw = 35
            const lo = [Infinity,Infinity,Infinity], hi = [-Infinity,-Infinity,-Infinity]
            for (const part of (pane.groups.OBST || [])) {
                for (let i=0; i<3; ++i) {
                    const k = "xyz"[i]
                    lo[i] = Math.min(lo[i], part.pos[k] - 50*part.scale[k])
                    hi[i] = Math.max(hi[i], part.pos[k] + 50*part.scale[k])
                }
            }
            const mid = lo.map((n,i) => (n+hi[i])/2)
            pane.target = Qt.vector3d(mid[0],mid[1],mid[2])
            pane.zoom = Math.min(12,245 / Math.hypot(hi[0]-lo[0],hi[1]-lo[1],hi[2]-lo[2]))
        }
    }
    signal clearChecks()
    signal toggleTree()
    signal editRequested()
    readonly property bool current: parser.current
    readonly property var selected: {
        if (!current) return null
        let lo = 0, hi = objects.length
        while (lo < hi) {
            const mid = (lo + hi) >> 1
            if (objects[mid].end <= cursor) lo = mid + 1
            else hi = mid
        }
        return lo < objects.length && objects[lo].start <= cursor ? objects[lo] : null
    }
    onCursorChanged: {
        if (marked !== cursor) marked = -1
        if (Object.keys(diagnosticColors).length) diagnosticColors = ({})
    }
    onLayerMaskChanged: marked = -1
    property vector3d target: Qt.vector3d(0,0,0)
    property bool roof: true
    property bool exterior: true
    property bool grid: false
    readonly property var objects: parser.scene.objects || []
    readonly property var levels: parser.scene.floors || []
    readonly property var meshes: parser.scene.meshes || []
    readonly property real minZ: parser.scene.minZ ?? 0
    readonly property real maxZ: parser.scene.maxZ ?? 0
    property var cuts: [-Infinity, Infinity]
    readonly property real cutLow: cuts[0]
    readonly property real cutHigh: cuts[1]
    readonly property var slice: {
        const lo = Math.max(minZ, Math.min(maxZ, cuts[0]))
        return [lo, Math.min(maxZ, Math.max(lo, cuts[1]))]
    }
    readonly property real lower: slice[0]
    readonly property real upper: slice[1]
    readonly property bool software: GraphicsInfo.api === GraphicsInfo.Software
    readonly property bool directSlice: software && !grid && !inspectedPair
    // A replacement scene discards the old keys, even when bounds match.
    readonly property var sections: parser.scene.parts ? [] : null
    readonly property var section: {
        if (!sections) return {layers: {}}
        const bounds = directSlice ? [minZ, maxZ] : slice
        const split = !software && !inspectedPair
        const key = [bounds[0], bounds[1], roof, exterior, grid, split].join("/")
        const index = sections.findIndex(row => row.key === key)
        if (index >= 0) {
            const row = sections.splice(index, 1)[0]
            sections.unshift(row)
            return row
        }
        const layers = parser.section(bounds[0], bounds[1], roof, exterior, grid, split)
        const row = {key, layers}
        sections.unshift(row)
        if (sections.length > 5) sections.pop()
        return row
    }
    readonly property var groups: {
        const layers = section.layers
        if (!inspectedPair) return layers
        return {OBST: (layers.OBST || []).filter(p => inspectedPair.includes(p.start))}
    }
    function topView() {
        trackedStart = -1
        marked = -1
        yaw = 0
        pitch = -90
        zoom = 1.42
        target = Qt.vector3d(0,0,0)
    }
    function floorAt(i) {
        trackedStart = -1
        marked = -1
        const f = levels[i]
        cuts = f ? [f.low, f.high] : [-Infinity, Infinity]
        floorBox.currentIndex = i + 1
        target = Qt.vector3d(0,0,0)
        if (f)
            topView()
        else
            zoom = 1
    }
    property int trackedStart: -1
    function trackEdit(start) {
        trackedStart = start
    }
    function syncTarget() {
        if (!current || trackedStart < 0)
            return
        const o = selected
        if (!o || o.start !== trackedStart) {
            trackedStart = -1
            return
        }
        if (o.fire || o.kind === "DEVC") {
            target = Qt.vector3d(o.target.x, o.target.z, -o.target.y)
            cuts = [Math.max(minZ, o.low - 1.0), Math.min(maxZ, o.high + 0.15)]
            floorBox.currentIndex = -1
            marked = o.start
        } else if (o.high < lower || o.low > upper) {
            floorAt(-1)
        }
    }
    // Wait for selected and objects to reflect the same document revision.
    onCurrentChanged: {
        if (current) { Qt.callLater(pane.restoreView); Qt.callLater(pane.syncTarget) }
        else {
            diagnosticColors = ({})
            tools.clear()
            overlaps.close()
        }
    }
    function locate(o, cameraOnly = false) {
        if (!parser.current)
            return
        if (tools.plan) tools.activate("Orbit")
        if (o.high <= lower || o.low >= upper)
            floorAt(-1)
        if (o.roof) roof = true
        if (o.exterior) exterior = true
        layerMask |= 1 << ["MESH","OBST","VENT","HOLE","DEVC"].indexOf(o.kind)
        target = Qt.vector3d(o.target.x, o.target.z, -o.target.y)
        zoom = 2
        if (o.fire || o.kind === "DEVC") {
            // Expose the target below any overlapping roof or upper storey.
            yaw = 0
            pitch = -90
            cuts = [Math.max(minZ, o.low - 1.0), Math.min(maxZ, o.high + 0.15)]
            floorBox.currentIndex = -1
            zoom = 4
        }
        if (tools.mode === "Move" && pitch === -90) tools.activate("Move")
        if (cameraOnly) {
            trackedStart = marked = -1
            return
        }
        pane.picked(o.start, o.end)
        trackedStart = o.start
        marked = (o.fire || o.kind === "DEVC") ? o.start : -1
    }
    color: "#142132"
    clip: true
    property real yaw: 34
    property real pitch: -26
    property real zoom: 1
    readonly property int count: parser.scene.count || 0
    readonly property var issues: parser.current ? (parser.scene.diagnostics || []) : []
    readonly property int skipped: parser.scene.skipped || 0
    readonly property var firstIssue: Object.keys(diagnosticColors).length && focusedIssue ? focusedIssue : issues[0]
    readonly property vector3d span: parser.scene.span || Qt.vector3d(0, 0, 0)

    Connections { target: prefs; function onLanguageChanged() { parser.retranslate() } }
    FdsScene {
        id: parser
        Component.onCompleted: attach(pane.document)
    }

    SoftwareView {
        id: fallback
        anchors.fill: viewport
        visible: pane.software
        clipRange: pane.directSlice && (pane.lower > pane.minZ || pane.upper < pane.maxZ)
                   ? [pane.lower, pane.upper, parser.scene.center.z, parser.scene.factor] : []
        groups: visible ? pane.groups : ({})
        layerMask: pane.layerMask
        cursor: pane.cursor
        checks: pane.displayChecks
        target: pane.target
        yaw: pane.yaw
        pitch: pane.pitch
        zoom: pane.zoom
    }

    Loader {
        id: viewport
        active: !fallback.visible
        anchors.fill: parent
        anchors.topMargin: pane.toolsVisible ? 144 : 48
        anchors.bottomMargin: 120
        sourceComponent: View3D {
            camera: tools.ortho ? overhead : orbit
            environment: SceneEnvironment {
                antialiasingMode: SceneEnvironment.MSAA
                antialiasingQuality: SceneEnvironment.High
            }
            Node {
                position: pane.target
                eulerRotation.y: pane.yaw
                Node {
                    eulerRotation.x: pane.pitch
                    OrthographicCamera {
                        id: overhead
                        z: 490
                        horizontalMagnification: Math.max(1, Math.min(viewport.width, viewport.height)) * pane.zoom / 340
                        verticalMagnification: horizontalMagnification
                    }
                    PerspectiveCamera {
                        id: orbit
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
            SectionCache {
                section: pane.inspectedPair ? {layers: pane.groups} : pane.section
                cursor: pane.cursor
                checks: pane.displayChecks
                layerMask: pane.layerMask
            }
        }
    }

    Row {
        x: 14
        visible: pane.toolsVisible
        y: 48
        spacing: 4
        Repeater {
            id: filters
            model: ["MESH", "OBST", "VENT", "HOLE", "DEVC"]
            Rectangle {
                required property string modelData
                required property int index
                readonly property bool enabledLayer: (pane.layerMask & (1 << index)) !== 0
                width: Math.min(60, (pane.width - 44) / 5)
                height: 24
                radius: 4
                color: enabledLayer ? "#2a5067" : "#1d3142"
                Text {
                    anchors.centerIn: parent
                    text: parent.modelData
                    font.pixelSize: 11
                    color: parent.enabledLayer ? "#dbf6ff" : "#8192a3"
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: pane.layerMask ^= (1 << parent.index)
                }
            }
        }
    }
    Row {
        visible: pane.toolsVisible
        x: 14; y: 80
        spacing: 4
        Repeater {
            model: [qsTr("Objects"),qsTr("Roof"),qsTr("ExtWall"),qsTr("Grid XY"),qsTr("Top")]
            Rectangle {
                required property string modelData
                required property int index
                width: Math.min(75, (pane.width - 44)/5)
                height: 25
                radius: 4
                property bool active: [false, pane.roof, pane.exterior, pane.grid, pane.pitch === -90][index]
                color: active ? "#186b70" : action.containsMouse ? "#37536e" : "#263d55"
                Text {
                    anchors.centerIn: parent
                    text: parent.modelData
                    color: "#e1f3fc"
                    font.pixelSize: 12
                }
                MouseArea {
                    id: action
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        switch(parent.index) {
                        case 0: pane.toggleTree(); break
                        case 1: pane.roof = !pane.roof; break
                        case 2: pane.exterior = !pane.exterior; break
                        case 3: pane.grid = !pane.grid; break
                        case 4: pane.topView(); break
                        }
                    }
                }
            }
        }
    }
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 14
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 57
        color: "#20374c"
        radius: 6
        height: 58
        ComboBox {
            id: floorBox
            x: 9; y: 13
            width: 113
            height: 32
            displayText: currentIndex < 0 ? qsTr("Custom") : currentText
            model: [qsTr("All levels")].concat(pane.levels.map(f => f.name))
            onActivated: i => pane.floorAt(i - 1)
        }
        Text {
            x: 139; y: 7
            color: "#dbeef6"
            font.pixelSize: 12
            text: "Z   " + pane.lower.toFixed(2) + "  —  " + pane.upper.toFixed(2) + " m"
        }
        RangeSlider {
            id: cut
            x: 130; y: 23
            width: parent.width - x - 10
            height: 32
            from: pane.minZ
            to: Math.max(pane.maxZ, from + 0.00001)
            first.value: pane.lower
            second.value: pane.upper
            first.onMoved: {
                pane.trackedStart = -1
                pane.marked = -1
                pane.cuts = [first.value, pane.cutHigh]
                floorBox.currentIndex = -1
            }
            second.onMoved: {
                pane.trackedStart = -1
                pane.marked = -1
                pane.cuts = [pane.cutLow, second.value]
                floorBox.currentIndex = -1
            }
        }
    }
    Rectangle {
        anchors.centerIn: viewport
        width: 34; height: 34; radius: 17
        color: "transparent"
        border.width: 2; border.color: "#ffea70"
        visible: pane.marked === pane.cursor && pane.marked >= 0
    }
    property int marked: -1
    MouseArea {
        anchors.fill: viewport
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton
        property bool panning
        property point previous
        property point origin
        property bool dragged
        cursorShape: tools.plan && !panning ? Qt.CrossCursor : pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        onPressed: function(mouse) {
            previous = origin = Qt.point(mouse.x, mouse.y)
            dragged = false
            panning = mouse.button === Qt.MiddleButton || tools.mode === "Pan" || !!(mouse.modifiers & Qt.ShiftModifier)
            if (tools.plan && !panning) tools.start(mouse.x,mouse.y)
        }
        onPositionChanged: function(mouse) {
            if (!pressed)
                return
            if (!dragged && Math.hypot(mouse.x - origin.x, mouse.y - origin.y) < 4)
                return
            dragged = true
            if (panning)
                tools.pan(mouse.x-previous.x,mouse.y-previous.y)
            else if (tools.plan)
                tools.update(mouse.x,mouse.y)
            else {
                pane.yaw -= (mouse.x - previous.x) * 0.45
                pane.pitch = Math.max(-89, Math.min(89, pane.pitch - (mouse.y - previous.y) * 0.45))
            }
            previous = Qt.point(mouse.x, mouse.y)
        }
        onReleased: function(mouse) {
            if (!panning && tools.plan && dragged) {
                tools.update(mouse.x,mouse.y)
                tools.finish()
            }
            panning = false
        }
        onCanceled: { tools.clear(); panning = false }
        onClicked: function(mouse) {
            if (dragged || !parser.current || tools.plan || mouse.button !== Qt.LeftButton)
                return
            if (fallback.visible) {
                const item = fallback.pick(mouse.x, mouse.y)
                if (item)
                    pane.pickPart(item, mouse.modifiers)
                return
            }
            const hit = viewport.item.pick(mouse.x, mouse.y)
            if (hit.objectHit) {
                const part = hit.objectHit.items[hit.instanceIndex]
                if (part)
                    pane.pickPart(part, mouse.modifiers)
            }
        }
        onWheel: function(wheel) {
            pane.zoom = Math.max(0.25, Math.min(12, pane.zoom * Math.pow(1.15, wheel.angleDelta.y / 120)))
        }
        onDoubleClicked: if (!tools.plan) pane.reset()
    }
    ViewTools {
        id: tools
        objectName: "tools"
        anchors.fill: viewport
        pane: pane
        center: parser.scene.center || Qt.vector3d(0,0,0)
        factor: parser.scene.factor || 1
        software: fallback.visible
    }
    function reset() {
        inspectedPair = null
        tools.activate("Orbit")
        tools.snap = false
        trackedStart = -1
        floorAt(-1)
        layerMask = 31
        roof = exterior = true
        grid = false
        yaw = 34
        pitch = -26
        zoom = 1
    }

    Button {
        visible: !!pane.inspectedPair
        anchors.horizontalCenter: viewport.horizontalCenter
        anchors.bottom: viewport.bottom
        anchors.bottomMargin: 5
        text: qsTr("2 selected   ·   Show all")
        onClicked: pane.endInspection()
    }
    Text {
        x: 18
        y: 17
        width: pane.width - 241
        elide: Text.ElideRight
        text: qsTr("3D   /   Objects: %1").arg(pane.count)
        font.bold: true
        color: "#eff6ff"
    }
    Button {
        anchors.right: parent.right
        anchors.rightMargin: 108
        y: 10
        width: 108
        height: 30
        enabled: !!pane.selected
        text: qsTr("Properties  F6")
        onClicked: pane.editRequested()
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
            width: Math.max(0, pane.width - 32)
            elide: Text.ElideRight
            text: pane.firstIssue ? qsTr("Line %1 · %2 (%3)").arg(pane.firstIssue.line)
                                   .arg(pane.firstIssue.message).arg(pane.issues.length)
                               : "X " + Number(pane.span.x.toPrecision(4)) + "   Y " + Number(pane.span.y.toPrecision(4))
                                 + "   Z " + Number(pane.span.z.toPrecision(4)) + "  m"
            color: pane.issues.length ? "#ffc456" : "#c2d7ea"
        }
        Text {
            width: pane.width - 32
            elide: Text.ElideRight
            text: {
                if (pane.inspectedPair) return qsTr("Green: chosen object    ·    Orange: intersecting object")
                if (!pane.grid) return qsTr("Click to select   ·   Shift+drag to pan   ·   Scroll to zoom")
                if (!pane.meshes.length) return qsTr("Grid needs MESH with IJK")
                const m = pane.meshes[0], n = m.cells
                const d = m.high.minus(m.low)
                return "IJK   " + [n.x,n.y,n.z].join(" × ") + "    Δ   " +
                    [d.x/n.x,d.y/n.y,d.z/n.z].map(x => x.toFixed(3)).join(" × ") + " m"
            }
            color: "#91aac3"
        }
    }
}
