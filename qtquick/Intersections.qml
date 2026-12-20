import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: panel
    required property var parser
    required property var objects
    property var report: ({pairs: []})
    property var lookup: ({})
    signal showPair(var a, var b)
    modal: true
    focus: true
    anchors.centerIn: parent
    width: 690
    height: Math.min(530, parent.height - 44)
    padding: 18
    background: Rectangle { radius: 8; color: (prefs.dark ? "#172636" : "#f6f9fc"); border.color: "#acbfce" }
    function refresh() {
        const map = {}
        for (const o of objects)
            map[o.start] = o
        lookup = map
        report = parser.intersections(threshold.value / 1000)
        results.positionViewAtBeginning()
    }
    onAboutToShow: refresh()
    contentItem: ColumnLayout {
        spacing: 10
        RowLayout {
            Label { text: qsTr("OBST overlaps"); color: (prefs.dark ? "#e0ebf9" : "#173851"); font.bold: true; font.pixelSize: 19 }
            Item { Layout.fillWidth: true }
            Label { text: qsTr("Min. depth, mm") }
            SpinBox {
                id: threshold
                from: 0; to: 100000; value: 10
                editable: true
                onValueModified: panel.refresh()
            }
        }
        Label {
            text: (panel.report.partial ? qsTr("Partial scan  ·  ") : "") + panel.report.pairs.length
                  + qsTr(" pairs   /   All levels, after HOLE cuts. Click a name to select both and go to that line.")
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            color: (prefs.dark ? "#a8c0d3" : "#415e77")
        }
        Rectangle {
            Layout.fillWidth: true; height: 28; color: (prefs.dark ? "#233749" : "#dfebf4")
            Row {
                anchors.verticalCenter: parent.verticalCenter
                x: 8
                Repeater {
                    model: [qsTr("Object A"), qsTr("Object B"), qsTr("Overlap X × Y × Z, m")]
                    Label {
                        required property string modelData
                        width: 210; text: modelData; color: (prefs.dark ? "#dceaf8" : "#284860"); font.bold: true
                    }
                }
            }
        }
        ListView {
            id: results
            Layout.fillHeight: true; Layout.fillWidth: true
            model: panel.report.pairs
            clip: true
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                id: pair
                required property var modelData
                required property int index
                width: results.width
                height: 32
                color: index%2 ? (prefs.dark ? "#172636" : "#edf3f8") : "#ffffff"
                Row {
                    anchors.verticalCenter: parent.verticalCenter
                    x: 8
                    Repeater {
                        model: [pair.modelData.a, pair.modelData.b]
                        Text {
                            required property int modelData
                            property var entry: panel.lookup[modelData]
                            width: 210
                            textFormat: Text.PlainText
                            text: entry ? entry.line + "   " + (entry.id || "OBST") : ""
                            elide: Text.ElideRight
                            color: (prefs.dark ? "#7bcaff" : "#005c95")
                            font.underline: hover.containsMouse
                            MouseArea {
                                id: hover
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                hoverEnabled: true
                                onClicked: {
                                    const other = pair.modelData.a === parent.modelData ? pair.modelData.b : pair.modelData.a
                                    panel.showPair(parent.entry, panel.lookup[other])
                                    panel.close()
                                }
                            }
                        }
                    }
                    Text {
                        property vector3d d: pair.modelData.extent
                        text: [d.x,d.y,d.z].map(x => Number(x.toPrecision(4))).join(" × ")
                        width: 200; elide: Text.ElideRight; color: (prefs.dark ? "#b7d4ee" : "#36536a")
                    }
                }
            }
            Label { visible: results.count === 0; text: qsTr("No pairs above this threshold.") }
        }
        RowLayout {
            Label {
                text: qsTr("Review each pair. Intersections may be intentional.")
                color: (prefs.dark ? "#c8dbed" : "#526b80")
            }
            Item { Layout.fillWidth: true }
            Button { text: qsTr("Close"); onClicked: panel.close() }
        }
    }
}
