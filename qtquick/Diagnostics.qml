import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: panel
    required property var entries
    required property bool current
    signal navigate(var entry)
    function category(key) {
        return ({All:qsTr("All"),Reference:qsTr("Reference"),Duplicate:qsTr("Duplicate"),Domain:qsTr("Domain"),Preview:qsTr("Preview")})[key] || key
    }
    property string filter: "All"
    readonly property var rows: filter === "All" ? entries : entries.filter(e => e.category === filter)
    property int active: -1
    onRowsChanged: active = -1
    color: (prefs.dark ? "#172636" : "#f6f9fc")
    function selectRow(i) {
        if (!current || i < 0 || i >= rows.length) return
        active = i
        list.positionViewAtIndex(i,ListView.Contain)
        navigate(rows[i])
    }
    function advance(direction) {
        if (!rows.length) return
        selectRow(active < 0 ? (direction > 0 ? 0 : rows.length-1)
                             : (active+direction+rows.length)%rows.length)
    }
    RowLayout {
        id: bar
        x: 10; width: parent.width-20; height: 34; spacing: 5
        Repeater {
            model: ["All","Reference","Duplicate","Domain","Preview"]
            delegate: Rectangle {
                required property string modelData
                readonly property int n: modelData === "All" ? panel.entries.length :
                    panel.entries.filter(e => e.category === modelData).length
                height: 24; width: label.implicitWidth+20; radius: 5
                color: panel.filter === modelData ? "#195e73" : (prefs.dark ? "#233749" : "#dfebf4")
                Text {
                    id: label
                    anchors.centerIn: parent
                    text: panel.category(parent.modelData) + "  " + parent.n
                    color: panel.filter === parent.modelData ? "white" : (prefs.dark ? "#e0ebf9" : "#244960")
                    font.pixelSize: 12
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: panel.filter = parent.modelData
                }
            }
        }
        Item { Layout.fillWidth: true }
        ToolButton { text: "↑  Shift+F9"; enabled: panel.rows.length; onClicked: panel.advance(-1) }
        ToolButton { text: "↓  F9"; enabled: panel.rows.length; onClicked: panel.advance(1) }
    }
    ListView {
        id: list
        anchors.fill: parent
        anchors.topMargin: 35
        clip: true
        model: panel.rows
        ScrollBar.vertical: ScrollBar {}
        Text {
            x: 14; y: 8
            text: !panel.current ? qsTr("Checking…") : panel.entries.length ?
                  qsTr("No diagnostics in this category") : qsTr("No diagnostics from local checks")
            visible: list.count === 0
            color: (prefs.dark ? "#a8c0d3" : "#4b6479")
        }
        delegate: Rectangle {
            id: row
            required property var modelData
            required property int index
            width: list.width; height: 47
            color: panel.active === index ? (prefs.dark ? "#29516b" : "#d6ebf7") : hit.containsMouse ? (prefs.dark ? "#233749" : "#e5f1f8") : (prefs.dark ? "#172636" : "#f6f9fc")
            Text {
                x: 14; y: 6
                text: qsTr("Line %1").arg(row.modelData.line)
                font.bold: true; color: (prefs.dark ? "#e0ebf9" : "#244960")
            }
            Text {
                x: 14; y: 24
                text: panel.category(row.modelData.category)
                font.pixelSize: 11; color: (prefs.dark ? "#ffb77a" : "#975209")
            }
            Column {
                x: 110; y: 5; width: parent.width-130; spacing: 2
                Text {
                    width: parent.width
                    text: row.modelData.message
                    textFormat: Text.PlainText
                    color: (prefs.dark ? "#ffb77a" : "#552d06"); elide: Text.ElideRight
                }
                Text {
                    width: parent.width
                    text: (row.modelData.advice || qsTr("Review the record in the editor.")) +
                          (row.modelData.related.length ? qsTr("   ·   Linked objects: %1").arg(row.modelData.related.length) : "")
                    textFormat: Text.PlainText
                    color: (prefs.dark ? "#a8c0d3" : "#45677b"); font.pixelSize: 12; elide: Text.ElideRight
                }
            }
            MouseArea {
                id: hit
                anchors.fill: parent; hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: panel.selectRow(row.index)
            }
        }
    }
}
