import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: panel
    required property var documentModel
    signal applied(int pos)
    anchors.centerIn: parent
    width: Math.min(910,parent.width-26)
    height: Math.min(640,parent.height-16)
    padding: 0
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { color: (prefs.dark ? "#172636" : "#f5f8fb"); radius: 8 }
    property var catalog: ({entries:[],object:-1,materials:[],ramps:[]})
    property var item: ({kind:"SURF",values:{},rgb:[],start:-1,id:""})
    property var draft: ({})
    property string problem: ""
    readonly property bool surface: item.kind === "SURF"
    readonly property bool creating: item.start === -1
    readonly property bool dirty: Object.keys(draft).length>0 || cleanup.checked || assign.checked || (creating && nameField.text.length>0)
    readonly property var specs: surface ?
        [["RGB","0–255 × 3"],["TRANSPARENCY","0–1"],["MATL_ID",qsTr("Material")],["THICKNESS","m"],
         ["HRRPUA","kW/m²"],["TAU_Q","s"],["RAMP_Q",qsTr("Ramp")]] :
        [["DENSITY","kg/m³"],["CONDUCTIVITY","W/(m·K)"],["SPECIFIC_HEAT","kJ/(kg·K)"],["EMISSIVITY","0–1"]]
    function begin(cursor) {
        catalog = documentModel.materials(cursor)
        choose(catalog.entries[catalog.index] || fresh("SURF"))
        open()
    }
    function fresh(kind) { return {kind:kind,id:"",start:-1,values:{},rgb:[],uses:0} }
    function choose(entry) {
        item = entry
        draft = ({})
        nameField.text = entry.id
        cleanup.checked = assign.checked = false
        problem = ""
        for (let i=0;i<fields.count;i++) fields.itemAt(i).reset()
        if (form.contentItem) form.contentItem.contentY = 0
    }
    function change(key,value) {
        const next = Object.assign({},draft)
        if (value.trim() === (item.values[key] ?? "")) delete next[key]
        else next[key] = value.trim()
        draft = next
        problem = ""
    }
    function colorFor(rgb) {
        const v = (rgb || "").split(",").map(Number)
        return v.length === 3 && v.every(n => Number.isInteger(n) && n>=0 && n<=255)
               ? Qt.rgba(v[0]/255,v[1]/255,v[2]/255,1) : "#92a9ba"
    }
    function apply() {
        const result = documentModel.saveMaterial({revision:catalog.revision,kind:item.kind,
            start:item.start,id:nameField.text,values:draft,collapse:cleanup.checked,
            object:assign.checked ? catalog.object : -1})
        if (result.error) { problem = result.error; return }
        close()
        applied(result.start)
    }
    contentItem: RowLayout {
        spacing: 0
        Rectangle {
            Layout.preferredWidth: 268
            Layout.fillHeight: true
            color: "#14283b"
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 10
                Label { text: qsTr("Materials & surfaces"); color: "white"; font.pixelSize: 16; font.bold: true }
                RowLayout {
                    Layout.fillWidth: true
                    Button { text: "+ MATL"; Layout.fillWidth: true; enabled: !panel.dirty; onClicked: panel.choose(panel.fresh("MATL")) }
                    Button { text: "+ SURF"; Layout.fillWidth: true; enabled: !panel.dirty; onClicked: panel.choose(panel.fresh("SURF")) }
                }
                ListView {
                    id: definitions
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 4
                    model: panel.catalog.entries
                    ScrollBar.vertical: ScrollBar {}
                    delegate: Rectangle {
                        id: entry
                        required property var modelData
                        width: definitions.width-6; height: 54; radius: 5
                        color: modelData.start === panel.item.start ? "#176d71" : hit.containsMouse ? "#33526b" : "#20394e"
                        Rectangle {
                            x: 11; y: 17; width: 20; height: 20; radius: 4
                            color: panel.colorFor(entry.modelData.values.RGB)
                            border.color: "#a9c5d5"
                        }
                        Column {
                            x: 42; y: 7; spacing: 3; width: parent.width-46
                            Label {
                                width: parent.width; elide: Text.ElideRight; font.bold: true; color: "white"
                                textFormat: Text.PlainText
                                text: entry.modelData.id || qsTr("Unnamed")
                            }
                            Label {
                                text: entry.modelData.kind + "   ·   L" + entry.modelData.line +
                                      (entry.modelData.values.HRRPUA !== undefined ? qsTr("   ·   FIRE") : "")
                                color: "#c5e0ec"; font.pixelSize: 12
                            }
                        }
                        MouseArea {
                            id: hit; anchors.fill: parent; hoverEnabled: true
                            enabled: !panel.dirty
                            cursorShape: Qt.PointingHandCursor
                            onClicked: panel.choose(entry.modelData)
                        }
                    }
                }
                Label {
                    Layout.fillWidth: true; wrapMode: Text.Wrap
                    text: panel.dirty ? qsTr("Apply or reset edits before switching.") : qsTr("Ctrl+M  ·  Open from an object or definition")
                    color: "#a9c7d8"; font.pixelSize: 12
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 18; spacing: 9
            RowLayout {
                Rectangle {
                    visible: panel.surface
                    width: 46; height: 46; radius: 7
                    color: panel.colorFor(panel.draft.RGB ?? panel.item.values.RGB)
                    border.color: "#a6bbc9"
                }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 2
                    Label {
                        Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                        font.bold: true; font.pixelSize: 19; color: (prefs.dark ? "#e0ebf9" : "#153451")
                        text: (panel.creating ? qsTr("New ") : "") + panel.item.kind + (panel.creating ? "" : "   /   "+panel.item.id)
                    }
                    Label {
                        color: (prefs.dark ? "#a8c0d3" : "#4b687d"); font.pixelSize: 12
                        text: panel.surface ? qsTr("Surface & fire source   ·   References: %1").arg(panel.item.uses || 0)
                                            : qsTr("Thermal properties")
                    }
                }
                Button { text: qsTr("Reset"); enabled: panel.dirty; onClicked: panel.choose(panel.item) }
            }
            TextField {
                id: nameField
                visible: panel.creating
                placeholderText: qsTr("New ID")
                Layout.fillWidth: true
            }
            Rectangle {
                visible: panel.item.rgb.length>1
                Layout.fillWidth: true; implicitHeight: 62; color: (prefs.dark ? "#493b23" : "#fff1d2"); radius: 5
                Column {
                    anchors.fill: parent; anchors.leftMargin: 8; anchors.topMargin: 5
                    Label {
                        text: qsTr("Repeated RGB: ") + panel.item.rgb.join("   →   ")
                        textFormat: Text.PlainText; width: parent.width; elide: Text.ElideRight; color: (prefs.dark ? "#ffcb85" : "#874213")
                    }
                    CheckBox { id: cleanup; objectName: "cleanupRGB"; text: qsTr("Keep only the RGB value shown below") }
                }
            }
            ScrollView {
                id: form
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth
                Column {
                    width: form.availableWidth; spacing: 4
                    Repeater {
                        id: fields
                        model: panel.specs
                        RowLayout {
                            id: row
                            required property var modelData
                            readonly property string key: modelData[0]
                            readonly property bool link: key === "MATL_ID" || key === "RAMP_Q"
                            width: form.availableWidth-14; height: 39; spacing: 8
                            function reset() {
                                input.text = panel.item.values[key] ?? ""
                                options.currentIndex = options.find(input.text)
                            }
                            Component.onCompleted: reset()
                            Label { text: row.key; Layout.preferredWidth: 142; font.bold: true; color: (prefs.dark ? "#e0ebf9" : "#25445c") }
                            TextField {
                                id: input
                                objectName: "input_"+row.key
                                Layout.fillWidth: true; visible: !row.link
                                placeholderText: qsTr("Not set")
                                onTextEdited: panel.change(row.key,text)
                            }
                            ComboBox {
                                id: options
                                Layout.fillWidth: true; visible: row.link
                                model: row.key === "MATL_ID" ? panel.catalog.materials : panel.catalog.ramps
                                displayText: panel.draft[row.key] ?? panel.item.values[row.key] ?? qsTr("Not set")
                                onActivated: panel.change(row.key,currentText)
                            }
                            Label { Layout.preferredWidth: 93; color: (prefs.dark ? "#a8c0d3" : "#597386"); text: row.modelData[1] }
                        }
                    }
                }
            }
            CheckBox {
                id: assign
                visible: panel.surface && panel.catalog.object>=0
                text: qsTr("Assign to ") + (panel.catalog.objectName || "")
                Layout.fillWidth: true
            }
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap; textFormat: Text.PlainText
                color: panel.problem ? (prefs.dark ? "#ffb77a" : "#aa361f") : (prefs.dark ? "#a8c0d3" : "#4b687d")
                text: panel.problem || qsTr("Only edited fields change. Use the source for arrays and reactions.")
            }
            RowLayout {
                Item { Layout.fillWidth: true }
                Button { text: qsTr("Cancel"); onClicked: panel.close() }
                Button { text: qsTr("Apply"); highlighted: true; enabled: panel.dirty; onClicked: panel.apply() }
            }
        }
    }
}
