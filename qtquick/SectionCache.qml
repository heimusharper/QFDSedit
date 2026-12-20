import QtQuick
import QtQuick3D

Node {
    id: root
    required property var section
    required property int cursor
    required property var checks
    required property int layerMask
    property var cache: []
    property var current: null
    property bool ready: false

    Component {
        id: factory
        Node {
            id: storey
            property alias batches: repeater
            required property var layers
            visible: root.current === storey
            Repeater3D {
                id: repeater
                model: ["MESH", "OBST", "VENT", "HOLE", "DEVC", "POINT", "GRID",
                        "OBST_ALPHA", "VENT_ALPHA", "DEVC_ALPHA", "POINT_ALPHA"]
                delegate: Batch {
                    required property string modelData
                    required property int index
                    readonly property int layer: [0,1,2,3,4,4,-1,1,2,4,4][index]
                    cursor: root.cursor
                    checks: root.checks
                    source: modelData === "POINT" ? "#Sphere" : "#Cube"
                    items: storey.layers[modelData] || []
                    pickable: storey.visible && visible && modelData !== "GRID"
                    visible: items.length > 0 && (layer < 0 || (root.layerMask & (1 << layer)) !== 0)
                }
            }
        }
    }

    function showSection() {
        const key = section
        const index = cache.findIndex(row => row.key === key)
        const row = index >= 0 ? cache.splice(index,1)[0]
                              : {key, node: factory.createObject(root, {layers: section.layers})}
        cache.unshift(row)
        current = row.node
        if (cache.length > 5)
            cache.pop().node.destroy()
    }
    onSectionChanged: if (ready) showSection()
    Component.onCompleted: { ready = true; showSection() }
}
