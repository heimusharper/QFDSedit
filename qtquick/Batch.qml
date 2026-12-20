import QtQuick
import QtQuick3D

Model {
    id: batch
    required property var items
    required property int cursor
    required property var checks
    property var checkedIndices: []
    property var table: null
    property var selected: []
    pickable: visible
    visible: items.length > 0
    materials: PrincipledMaterial { baseColor: "white"; roughness: 0.85 }
    instancing: table
    property Component listFactory: Component { InstanceList {} }
    property Component entryFactory: Component { InstanceListEntry {} }

    function highlight() {
        if (!table)
            return
        for (const i of selected)
            table.instances[i].color = items[i].tint
        const hits = []
        // Fragments are ordered by source position.
        let lo = 0, hi = items.length
        while (lo < hi) {
            const mid = (lo + hi) >> 1
            if (items[mid].end <= cursor)
                lo = mid + 1
            else
                hi = mid
        }
        for (let i = lo; i < items.length && items[i].start <= cursor; ++i) {
            table.instances[i].color = "#ffe44c"
            hits.push(i)
        }
        for (const i of checkedIndices) {
            table.instances[i].color = checks[items[i].start] === 2 ? "#ff8c4c" : "#55ffbc"
            hits.push(i)
        }
        selected = hits
    }
    function markGroup() {
        const indices = []
        if (Object.keys(checks).length)
            for (let i = 0; i < items.length; ++i)
                if (checks[items[i].start]) indices.push(i)
        checkedIndices = indices
        highlight()
    }
    function rebuild() {
        const next = listFactory.createObject(batch)
        const alpha = items.length > 0 && items[0].tint.a < 1
        next.hasTransparency = alpha
        next.depthSortingEnabled = alpha
        for (const part of items) {
            const entry = entryFactory.createObject(next, {
                position: part.pos, scale: part.scale, color: part.tint
            })
            next.instances.push(entry)
        }
        const old = table
        selected = []
        table = next
        if (old)
            old.destroy()
        markGroup()
    }
    onChecksChanged: if (table) markGroup()
    onItemsChanged: if (table) rebuild()
    onCursorChanged: highlight()
    Component.onCompleted: rebuild()
}
