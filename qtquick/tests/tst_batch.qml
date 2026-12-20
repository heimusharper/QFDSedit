import QtQuick
import QtTest
import QtQuick3D
import ".."

Item {
    SectionCache {
        id: floors
        section: ({layers: {}})
        layerMask: 31
        cursor: -1
        checks: ({})
    }
    TestCase {
        name: "Batch"
        function floor(id) {
            function part(alpha) {
                return {start: id * 10, end: id * 10 + 3,
                        pos: Qt.vector3d(id,0,0), scale: Qt.vector3d(1,1,1),
                        tint: Qt.rgba(1,0,0,alpha)}
            }
            return {layers: {OBST: [part(1)], OBST_ALPHA: [part(0.5)]}}
        }
        function test_switch() {
            const initial = floor(1)
            floors.section = initial
            const first = floors.current
            const solid = first.batches.objectAt(1)
            const glass = first.batches.objectAt(7)
            verify(!solid.table.hasTransparency && glass.table.hasTransparency)
            verify(glass.table.depthSortingEnabled)
            floors.cursor = 11
            compare(solid.table.instances[0].color, Qt.color("#ffe44c"))
            floors.section = floor(2)
            verify(!first.visible && !solid.pickable)
            compare(floors.current.batches.objectAt(1).items[0].start, 20)
            floors.cursor = -1
            floors.section = initial
            compare(floors.current, first)
            verify(solid.pickable)
            compare(solid.items[0].start, 10)
            compare(solid.table.instances[0].color, Qt.rgba(1,0,0,1))
            floors.checks = ({10:2})
            compare(solid.table.instances[0].color, Qt.color("#ff8c4c"))
            floors.layerMask = 0
            verify(!solid.visible && !glass.visible)
            for (let i=3;i<10;++i) floors.section = floor(i)
            compare(floors.cache.length, 5)
            floors.section = ({layers: {}})
            compare(floors.current.batches.objectAt(1).items.length, 0)
        }
    }
}
