import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

Popup {
    id: config
    anchors.centerIn: parent
    width: 650
    padding: 22
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { radius: 8; color: (prefs.dark ? "#172636" : "#f6f9fc"); border.color: "#acbfce" }
    onAboutToShow: {
        solver.text = runner.settings.fds
        viewer.text = runner.settings.viewer
        folder.text = runner.settings.root
        mpi.text = runner.settings.launcher
        ranks.value = runner.settings.ranks
        threads.value = runner.settings.threads
    }
    FileDialog {
        id: choose
        property var target
        onAccepted: target.text = runner.local(selectedFile)
    }
    FolderDialog {
        id: directory
        onAccepted: folder.text = runner.local(selectedFolder)
    }
    contentItem: ColumnLayout {
        spacing: 9
        Label { text: qsTr("Simulation settings"); color: (prefs.dark ? "#e0ebf9" : "#173851"); font.bold: true; font.pixelSize: 20 }
        GridLayout {
            columns: 3
            rowSpacing: 10
            columnSpacing: 12
            Label { text: "FDS" }
            TextField { id: solver; Layout.fillWidth: true; placeholderText: qsTr("Executable path or fds on PATH") }
            Button { text: qsTr("Browse"); onClicked: { choose.target = solver; choose.open() } }
            Label { text: "Smokeview" }
            TextField { id: viewer; Layout.fillWidth: true; placeholderText: qsTr("Executable path or smokeview on PATH") }
            Button { text: qsTr("Browse"); onClicked: { choose.target = viewer; choose.open() } }
            Label { text: qsTr("MPI launcher") }
            TextField { id: mpi; Layout.fillWidth: true; placeholderText: qsTr("mpiexec or mpirun for multiple processes") }
            Button { text: qsTr("Browse"); onClicked: { choose.target = mpi; choose.open() } }
            Label { text: qsTr("Results") }
            TextField { id: folder; Layout.fillWidth: true }
            Button { text: qsTr("Browse"); onClicked: directory.open() }
        }
        RowLayout {
            Label { text: qsTr("Processes") }
            SpinBox { id: ranks; from: 1; to: 1024; editable: true; Layout.preferredWidth: 120 }
            Item { Layout.fillWidth: true }
            Label { text: qsTr("OpenMP threads per process") }
            SpinBox { id: threads; from: 1; to: 1024; editable: true; Layout.preferredWidth: 120 }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: ranks.value*threads.value > runner.cores ? (prefs.dark ? "#ffb77a" : "#9a4809") : (prefs.dark ? "#7ddad1" : "#126b65")
            text: qsTr("Requested threads: %1 · Logical CPUs: %2").arg(ranks.value*threads.value).arg(runner.cores)
                  + (ranks.value > 1 ? qsTr(" · MPI requires a compatible launcher and multiple meshes.") : qsTr(" · Direct launch"))
        }
        Label {
            text: qsTr("Each run saves the current editor text as case.fds in a new results folder. External files are not copied. Use absolute paths for dependencies.")
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            color: (prefs.dark ? "#a8c0d3" : "#466077")
        }
        RowLayout {
            Item { Layout.fillWidth: true }
            Button { text: qsTr("Cancel"); onClicked: config.close() }
            Button {
                text: qsTr("Save settings")
                highlighted: true
                enabled: folder.text.trim().length > 0
                onClicked: { runner.configure(solver.text, viewer.text, folder.text, mpi.text, ranks.value, threads.value); config.close() }
            }
        }
    }
}
