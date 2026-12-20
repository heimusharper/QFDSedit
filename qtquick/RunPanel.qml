import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

Rectangle {
    id: panel
    color: "#132437"
    property bool graph: false
    signal runRequested()
    signal settingsRequested()
    signal forceRequested()
    function readCsv() { csv.open() }
    function openViewer() { smv.open() }
    function monitorDemo() { graph = false; runner.demoRun() }
    function demo() { runner.example(); graph = true }
    FileDialog {
        id: csv
        nameFilters: ["CSV (*.csv *.CSV)", qsTr("All files (*)")]
        onAccepted: { seriesData.load(selectedFile); panel.graph = true }
    }
    FileDialog {
        id: smv
        nameFilters: ["Smokeview (*.smv)"]
        onAccepted: runner.smokeview(selectedFile)
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 6
        RowLayout {
            spacing: 8
            Button { text: qsTr("Run   F5"); enabled: !runner.running; highlighted: true; onClicked: panel.runRequested() }
            Button {
                text: runner.stopping ? qsTr("Force stop") : qsTr("Stop")
                enabled: runner.running
                onClicked: runner.stopping ? panel.forceRequested() : runner.stop()
            }
            Text {
                color: !!runner.failure ? "#ffaf8a" : "#b9e8e4"
                text: runner.state + (runner.caseId ? "  ·  " + runner.caseId : "")
                textFormat: Text.PlainText
                elide: Text.ElideRight
                Layout.maximumWidth: panel.width * 0.18
            }
            ProgressBar {
                Layout.fillWidth: true
                Layout.minimumWidth: 42
                value: Math.max(0,runner.progress)
                indeterminate: runner.running && runner.progress < 0
            }
            Text {
                text: runner.time.toFixed(2) + " s" + (runner.progress >= 0 ? "   " + Math.floor(100*runner.progress) + "%" : "")
                color: "#e1ecf5"
            }
            Button { text: qsTr("Folder"); enabled: !!runner.folder; onClicked: Qt.openUrlExternally(runner.url(runner.folder)) }
            Button { text: "Smokeview"; onClicked: runner.hasSmv ? runner.smokeview("") : smv.open() }
            Button { text: qsTr("Settings"); onClicked: panel.settingsRequested() }
        }
        RowLayout {
            Button { text: qsTr("Console"); highlighted: !panel.graph; onClicked: panel.graph = false }
            Button { text: qsTr("Chart"); highlighted: panel.graph; onClicked: panel.graph = true }
            ComboBox {
                visible: runner.results.length > 0
                model: runner.results
                Layout.preferredWidth: Math.min(210, panel.width*0.2)
                currentIndex: runner.results.indexOf(seriesData.path.split("/").pop())
                onActivated: i => { runner.plot(i); panel.graph = true }
            }
            ComboBox {
                visible: panel.graph && seriesData.channels.length > 0
                model: seriesData.channels
                currentIndex: seriesData.column
                Layout.preferredWidth: Math.min(220, panel.width*0.2)
                onActivated: i => seriesData.select(i)
            }
            Text {
                Layout.fillWidth: true
                text: panel.graph ? (seriesData.path.split("/").pop() + "   " + seriesData.status) : runner.folder
                elide: Text.ElideMiddle
                textFormat: Text.PlainText
                color: "#b1c8de"
            }
            Button { text: qsTr("Open CSV"); onClicked: csv.open() }
            Button { text: qsTr("Demo"); onClicked: panel.demo() }
        }
        Text {
            visible: !!runner.metrics
            Layout.fillWidth: true
            text: runner.metrics
            textFormat: Text.PlainText
            color: "#7de6d1"; font.pixelSize: 13
            elide: Text.ElideRight
        }
        Text {
            visible: !!runner.failure
            Layout.fillWidth: true
            text: runner.failure
            textFormat: Text.PlainText
            color: "#ffad85"; font.bold: true; elide: Text.ElideRight
            ToolTip.visible: errorHover.hovered
            ToolTip.text: runner.failure
            HoverHandler { id: errorHover }
        }
        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !panel.graph
            clip: true
            TextArea {
                readOnly: true
                text: runner.log || qsTr("Choose FDS in Settings, then press F5. Open CSV or Demo to explore a chart.")
                textFormat: TextEdit.PlainText
                color: "#cce8f4"
                selectionColor: "#325b77"
                font.family: "monospace"
                font.pixelSize: 13
                wrapMode: TextEdit.WrapAnywhere
                selectByMouse: true
                background: null
                onTextChanged: cursorPosition = length
            }
        }
        Canvas {
            id: plot
            visible: panel.graph
            Layout.fillWidth: true
            Layout.fillHeight: true
            onVisibleChanged: if (visible) requestPaint()
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            Connections { target: seriesData; function onChanged() { plot.requestPaint() } }
            onPaint: {
                const c = getContext("2d")
                c.clearRect(0,0,width,height)
                const points = seriesData.points
                c.font = "12px sans-serif"
                c.fillStyle = "#bed7ed"
                c.textAlign = "left"
                if (!points.length) {
                    c.fillText(seriesData.status || qsTr("Choose a CSV file with a Time column"),12,25)
                    return
                }
                let x0=Infinity, x1=-Infinity, y0=Infinity, y1=-Infinity
                for (const p of points) {
                    x0=Math.min(x0,p.x); x1=Math.max(x1,p.x)
                    y0=Math.min(y0,p.y); y1=Math.max(y1,p.y)
                }
                if (y0 === y1) { y0-=1; y1+=1 }
                if (x1 === x0) x1+=1
                const l=90, t=13, w=width-l-54, h=height-t-26
                if (h < 14 || w < 40) return
                c.lineWidth=1
                c.strokeStyle="#34506b"
                const ticks = h < 90 ? 2 : 4
                for (let i=0;i<=ticks;i++) {
                    const y=t+h*i/ticks
                    c.beginPath(); c.moveTo(l,y); c.lineTo(l+w,y); c.stroke()
                    c.textAlign="right"
                    c.fillText(Number((y1-(y1-y0)*i/ticks).toPrecision(4)).toString(),l-9,y+4)
                }
                c.textAlign="center"
                for (let i=0;i<=6;i++)
                    c.fillText(Number((x0+(x1-x0)*i/6).toPrecision(4))+" s",l+i*w/6,t+h+19)
                c.beginPath()
                for (let i=0;i<points.length;i++) {
                    const x=l+w*(points[i].x-x0)/(x1-x0)
                    const y=t+h*(y1-points[i].y)/(y1-y0)
                    if (i===0) c.moveTo(x,y)
                    else c.lineTo(x,y)
                    if (points.length<60) {
                        c.fillStyle="#60e6cf"; c.fillRect(x-2,y-2,4,4)
                    }
                }
                c.strokeStyle="#57e4c8"; c.lineWidth=2; c.stroke()
            }
        }
    }
}
