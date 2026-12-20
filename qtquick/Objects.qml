import QtQuick
import QtQuick.Controls

Rectangle {
    id: tree
    required property var objects
    required property int cursor
    required property var checks
    required property bool actionable
    readonly property int checkedCount: Object.keys(checks).length
    signal toggleEntries(var entries)
    signal operate(string action)
    signal clearChecks()
    required property var details
    signal editRequested()
    signal chosen(var entry)
    property var expanded: ({})
    property int mode: 0
    color: (prefs.dark ? "#172636" : "#edf3f8")
    clip: true
    readonly property var rows: {
        if (!visible)
            return []
        const groups = new Map()
        const filter = query.text.trim().toLowerCase()
        for (const o of objects) {
            if ((mode === 1 && !o.fire) || (mode === 2 && o.kind !== "DEVC"))
                continue
            const label = o.id || (o.kind + " · " + o.line)
            if (filter && !(o.kind + " " + label).toLowerCase().includes(filter))
                continue
            const key = o.kind + " / " + (o.group || "—")
            if (!groups.has(key))
                groups.set(key, [])
            groups.get(key).push({label, entry:o})
        }
        const list = []
        for (const key of groups.keys()) {
            const members = groups.get(key)
            const open = expanded[key] === undefined ? !!filter || mode !== 0 : expanded[key]
            list.push({key, open, label:key, count:members.length, members:members.map(m => m.entry)})
            if (open)
                for (const m of members)
                    list.push(m)
        }
        return list
    }
    function filterBy(index) {
        mode = index
        query.clear()
        expanded = ({})
        listing.positionViewAtBeginning()
    }
    Text {
        x: 12; y: 12
        text: qsTr("Objects") + "   " + tree.objects.length
        font.bold: true
        color: (prefs.dark ? "#e0ebf9" : "#233e57")
    }
    Button {
        anchors.right: parent.right
        anchors.rightMargin: 8
        y: 5
        width: 66; height: 27
        text: qsTr("+ New")
        onClicked: tree.operate("create")
    }
    Row {
        x: 8; y: 37
        spacing: 3
        Repeater {
            model: [qsTr("All"), qsTr("Fire"), qsTr("Devices")]
            Button {
                required property int index
                required property string modelData
                width: (tree.width - 22) / 3
                height: 28
                font.pixelSize: 12
                text: modelData
                highlighted: tree.mode === index
                onClicked: tree.filterBy(index)
            }
        }
    }
    TextField {
        id: query
        x: 8; y: 71
        width: parent.width - 16
        placeholderText: qsTr("Filter by ID or type")
        onTextChanged: tree.expanded = ({})
    }
    Row {
        id: tools
        x: 6
        y: query.y + query.height + 5
        spacing: 3
        Repeater {
            model: [qsTr("Move"),qsTr("Copy"),qsTr("Delete")]
            Button {
                required property int index
                required property string modelData
                text: modelData
                enabled: tree.actionable
                font.pixelSize: 12
                height: 27
                width: (tree.width - 18) / 3
                onClicked: tree.operate(["move","duplicate","delete"][index])
            }
        }
    }
    Text {
        id: counter
        x: 10
        y: tools.y + tools.height + 6
        width: tree.width - 18
        height: 19
        font.pixelSize: 11
        color: tree.checkedCount ? (prefs.dark ? "#71e2ce" : "#086554") : (prefs.dark ? "#adc8de" : "#517086")
        text: tree.checkedCount ? qsTr("%1 selected   ·   Clear ×").arg(tree.checkedCount) : qsTr("Ctrl+click to select a group")
        MouseArea {
            anchors.fill: parent
            enabled: tree.checkedCount > 0
            cursorShape: Qt.PointingHandCursor
            onClicked: tree.clearChecks()
        }
    }
    ListView {
        id: listing
        anchors.fill: parent
        anchors.bottomMargin: info.visible ? info.height : 0
        anchors.topMargin: counter.y + counter.height
        clip: true
        model: tree.rows
        ScrollBar.vertical: ScrollBar {}
        Text { x: 12; y: 12; text: qsTr("No matches"); visible: !listing.count; color: (prefs.dark ? "#a8c0d3" : "#607087") }
        delegate: Rectangle {
            required property var modelData
            width: listing.width
            height: 28
            readonly property var entry: modelData.entry
            readonly property var entries: entry ? [entry] : modelData.members
            readonly property bool marked: tree.checkedCount && entries.every(o => !!tree.checks[o.start])
            color: marked ? (prefs.dark ? "#155d56" : "#a3f4d8") : entry && tree.cursor >= entry.start && tree.cursor < entry.end ? (prefs.dark ? "#6c5428" : "#ffedac")
                 : mouse.containsMouse ? (prefs.dark ? "#284866" : "#d2e6f4") : entry ? (prefs.dark ? "#213549" : "#f8fbff") : tree.color
            Text {
                x: parent.entry ? 23 : 8
                width: parent.width - x - 46
                anchors.verticalCenter: parent.verticalCenter
                text: (parent.entry ? "" : parent.modelData.open ? "▾  " : "▸  ") + parent.modelData.label
                font.pixelSize: 12
                font.bold: !parent.entry
                color: (prefs.dark ? "#dceaf8" : "#25445b")
                elide: Text.ElideRight
            }
            Text {
                anchors.right: parent.right
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                text: parent.entry ? parent.entry.line : parent.modelData.count
                color: (prefs.dark ? "#abc9e4" : "#59728c")
                font.pixelSize: 11
            }
            MouseArea {
                id: mouse
                anchors.fill: parent
                hoverEnabled: true
                onClicked: function(event) {
                    if (event.modifiers & Qt.ControlModifier)
                        tree.toggleEntries(parent.entries)
                    else if (parent.entry)
                        tree.chosen(parent.entry)
                    else {
                        const state = Object.assign({}, tree.expanded)
                        state[parent.modelData.key] = !parent.modelData.open
                        tree.expanded = state
                    }
                }
            }
        }
    }
    Rectangle {
        id: info
        visible: !!tree.details.values && !tree.checkedCount && tree.height > 430
        width: parent.width
        height: 185
        anchors.bottom: parent.bottom
        color: (prefs.dark ? "#233749" : "#dae7f1")
        Column {
            x: 12; y: 10
            width: parent.width - 24
            spacing: 5
            Text {
                width: parent.width
                text: (tree.details.kind || "") + "   /   " + (tree.details.id || "—")
                font.bold: true
                elide: Text.ElideRight
                color: (prefs.dark ? "#e0ebf9" : "#173d5c")
            }
            Text {
                width: parent.width
                text: [tree.details.key, tree.details.surface, tree.details.quantity, "m"].filter(x => !!x).join("  ·  ")
                color: (prefs.dark ? "#a8c0d3" : "#4c6577")
                elide: Text.ElideRight
            }
            Repeater {
                model: info.visible ? 3 : 0
                Text {
                    required property int index
                    text: {
                        const vals = tree.details.values
                        if (!vals) return ""
                        const fmt = s => Number(s.replace(/[Dd]/,"e")).toString()
                        const value = vals.length === 3 ? fmt(vals[index])
                                    : fmt(vals[2*index]) + " … " + fmt(vals[2*index+1])
                        return "XYZ"[index] + "   " + value
                    }
                    width: parent.width
                    elide: Text.ElideRight
                    font.family: "monospace"
                    font.pixelSize: 12
                    color: (prefs.dark ? "#e0ebf9" : "#173d5c")
                }
            }
            Button {
                width: parent.width
                text: qsTr("Edit coordinates   F6")
                onClicked: tree.editRequested()
            }
        }
    }
}
