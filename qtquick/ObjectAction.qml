import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: panel
    required property var documentModel
    property string operation: "create"
    property var selection: []
    property int revision
    property string problem
    readonly property bool creating: operation === "create"
    readonly property bool removing: operation === "delete"
    readonly property string kind: typeBox.currentText
    readonly property bool box: creating && kind !== "DEVC"
    readonly property string verb: ({create: qsTr("Create"), duplicate: qsTr("Duplicate"),
                                     move: qsTr("Move"), delete: qsTr("Delete")})[operation]
    signal completed(int start, int end)
    modal: true
    focus: true
    anchors.centerIn: parent
    width: 510
    padding: 20
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { radius: 8; color: (prefs.dark ? "#172636" : "#f6f9fc"); border.color: "#acbfce" }
    function begin(action, objects) {
        selection = objects
        revision = documentModel.revision()
        operation = action
        problem = ""
        nameField.clear()
        typeBox.currentIndex = 0
        defaults()
        open()
    }
    onOpened: {
        if (panel.creating) nameField.forceActiveFocus()
        else if (!panel.removing) {
            fields.itemAt(0).field.forceActiveFocus()
            fields.itemAt(0).field.selectAll()
        } else cancel.forceActiveFocus()
    }
    function defaults() {
        extra.text = kind === "DEVC" ? "TEMPERATURE" : kind === "MESH" ? "10,10,10"
                   : kind === "VENT" ? "OPEN" : ""
        for (let i = 0; i < fields.count; ++i)
            fields.itemAt(i).field.text = box && i%2 && !(kind === "VENT" && i === 5) ? "1" : "0"
    }
    function preset(values) {
        for (let i = 0; i < fields.count; ++i)
            fields.itemAt(i).field.text = String(Number(values[i].toFixed(6)))
    }
    function apply() {
        const values = []
        for (let i = 0; i < fields.count; ++i)
            values.push(fields.itemAt(i).field.text.trim())
        const result = documentModel.changeObjects({
            revision, action:operation, kind, id:nameField.text, extra:extra.text,
            starts:selection.map(o => o.start), values
        })
        if (result.error) {
            problem = result.error
            return
        }
        close()
        completed(result.start, result.end)
    }
    contentItem: ColumnLayout {
        spacing: 12
        Label {
            text: panel.creating ? qsTr("New object") : panel.verb + "  ·  " + panel.selection.length
            color: (prefs.dark ? "#e0ebf9" : "#173851")
            font.bold: true
            font.pixelSize: 19
        }
        Label {
            visible: !panel.creating
            Layout.fillWidth: true
            textFormat: Text.PlainText
            text: panel.selection.slice(0, 4).map(o => o.id || o.kind + " L" + o.line).join(", ")
                  + (panel.selection.length > 4 ? "  …" : "")
            elide: Text.ElideRight
            color: (prefs.dark ? "#a8c0d3" : "#38566b")
        }
        RowLayout {
            visible: panel.creating
            ComboBox {
                id: typeBox
                objectName: "newKind"
                model: ["OBST","HOLE","VENT","DEVC","MESH"]
                onActivated: panel.defaults()
            }
            TextField {
                id: nameField
                objectName: "newId"
                Layout.fillWidth: true
                placeholderText: qsTr("Unique ID")
            }
        }
        Label {
            visible: !panel.removing
            text: panel.creating ? (panel.box ? "XB  ·  m" : "XYZ  ·  m") : qsTr("Offset in metres")
            color: "#375773"
        }
        GridLayout {
            columns: panel.box ? 2 : 1
            Layout.fillWidth: true
            columnSpacing: 14
            rowSpacing: 7
            visible: !panel.removing
            Repeater {
                id: fields
                model: panel.removing ? [] : panel.box ? ["X min","X max","Y min","Y max","Z min","Z max"]
                     : panel.creating ? ["X","Y","Z"] : ["ΔX","ΔY","ΔZ"]
                RowLayout {
                    required property int index
                    required property string modelData
                    property alias field: value
                    Layout.fillWidth: true
                    Label { text: parent.modelData; Layout.preferredWidth: 48; color: (prefs.dark ? "#a8c0d3" : "#3b5870") }
                    TextField {
                        id: value
                        objectName: "actionValue" + parent.index
                        Layout.fillWidth: true
                        Layout.preferredWidth: 145
                        font.family: "monospace"
                        selectByMouse: true
                    }
                }
            }
        }
        RowLayout {
            visible: panel.creating && panel.kind !== "HOLE"
            Label {
                text: panel.kind === "DEVC" ? "QUANTITY" : panel.kind === "MESH" ? "IJK" : "SURF_ID"
                color: "#375773"
            }
            TextField {
                id: extra
                Layout.fillWidth: true
                placeholderText: qsTr("Optional")
            }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: panel.problem || panel.removing ? "#a13328" : "#476579"
            text: panel.problem || (panel.removing ? qsTr("Delete these records? References elsewhere will remain unchanged.")
                : panel.creating ? qsTr("The record will be added before TAIL or at the end of the file.")
                : panel.operation === "duplicate" ? qsTr("Copies get new IDs. Zero offset places them on the originals.")
                : qsTr("Only selected objects will move. Ctrl+Z undoes the entire change."))
        }
        RowLayout {
            Item { Layout.fillWidth: true }
            Button { id: cancel; text: qsTr("Cancel"); onClicked: panel.close() }
            Button {
                text: panel.verb
                highlighted: !panel.removing
                onClicked: panel.apply()
            }
        }
    }
}
