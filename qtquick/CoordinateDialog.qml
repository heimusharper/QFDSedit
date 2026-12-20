import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: panel
    required property var documentModel
    property var record: ({values: []})
    property string problem: ""
    property bool shifting: false
    readonly property bool box: record.key === "XB"
    readonly property var labels: shifting ? ["ΔX", "ΔY", "ΔZ"]
                                  : box ? ["X min","X max","Y min","Y max","Z min","Z max"] : ["X","Y","Z"]
    signal applied(int start, int end)
    modal: true
    focus: true
    anchors.centerIn: parent
    width: 530
    padding: 21
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { radius: 9; color: (prefs.dark ? "#172636" : "#f6f9fc"); border.color: "#acbfce" }
    function edit(data) {
        problem = ""
        shifting = false
        record = data
        resetInputs()
        open()
        Qt.callLater(function() {
            if (inputs.count) {
                inputs.itemAt(0).field.forceActiveFocus()
                inputs.itemAt(0).field.selectAll()
            }
        })
    }
    function resetInputs() {
        for (let i = 0; i < inputs.count; ++i)
            setValue(i, shifting ? "0" : record.values[i])
    }
    function setValue(index, text) {
        inputs.itemAt(index).field.text = text
    }
    function apply() {
        const numbers = []
        const offsets = []
        if (shifting) {
            for (let i = 0; i < 3; ++i) {
                const s = inputs.itemAt(i).field.text.trim()
                if (!/^[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eEdD][+-]?\d+)?$/.test(s)) {
                    problem = qsTr("Enter a numeric offset for each axis.")
                    return
                }
                offsets.push(Number(s.replace(/[Dd]/, "e")))
            }
        }
        let length = record.source.length
        for (let i = 0; i < record.values.length; ++i) {
            const original = record.values[i]
            let value
            if (shifting) {
                const offset = offsets[box ? Math.floor(i / 2) : i]
                const n = Number(original.replace(/[Dd]/,"e")) + offset
                value = offset === 0 ? original : String(Number(n.toPrecision(15)))
            } else {
                value = inputs.itemAt(i).field.text.trim()
            }
            numbers.push(value)
            length += value.length - original.length
        }
        const start = record.start
        problem = documentModel.applyCoordinates(record, numbers)
        if (!problem) {
            close()
            applied(start, start + length)
        }
    }
    contentItem: ColumnLayout {
        spacing: 12
        Label {
            text: panel.record.kind + "   /   " + (panel.record.id || qsTr("Unnamed"))
            font.bold: true
            font.pixelSize: 19
            color: (prefs.dark ? "#e0ebf9" : "#173851")
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        Label {
            text: [panel.record.key, panel.record.surface, panel.record.quantity, qsTr("Metres")].filter(x => !!x).join("   ·   ")
            color: "#42637b"
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        RowLayout {
            Button {
                text: qsTr("Coordinates")
                highlighted: !panel.shifting
                onClicked: if (panel.shifting) { panel.shifting = false; panel.problem = ""; panel.resetInputs() }
            }
            Button {
                text: qsTr("Move by")
                highlighted: panel.shifting
                onClicked: if (!panel.shifting) { panel.shifting = true; panel.problem = ""; panel.resetInputs() }
            }
        }
        GridLayout {
            columns: panel.shifting || !panel.box ? 1 : 2
            columnSpacing: 16
            rowSpacing: 8
            Layout.fillWidth: true
            Repeater {
                id: inputs
                model: panel.labels
                RowLayout {
                    required property int index
                    required property string modelData
                    property alias field: value
                    Layout.fillWidth: true
                    Label {
                        text: parent.modelData
                        Layout.preferredWidth: 50
                        color: (prefs.dark ? "#a8c0d3" : "#3b5870")
                    }
                    TextField {
                        id: value
                        objectName: "coordinate" + parent.index
                        Layout.fillWidth: true
                        Layout.preferredWidth: 150
                        font.family: "monospace"
                        selectByMouse: true
                        onAccepted: panel.apply()
                    }
                }
            }
        }
        Label {
            Layout.fillWidth: true
            text: panel.problem || qsTr("Apply updates the text. Ctrl+Z undoes the entire edit.")
            color: panel.problem ? "#ad392b" : "#4c6a7f"
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            Button { text: qsTr("Reset"); onClicked: { panel.resetInputs(); panel.problem = "" } }
            Item { Layout.fillWidth: true }
            Button { text: qsTr("Cancel"); onClicked: panel.close() }
            Button { text: qsTr("Apply"); highlighted: true; onClicked: panel.apply() }
        }
    }
}
