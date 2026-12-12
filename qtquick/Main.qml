import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtCore

ApplicationWindow {
    id: window
    width: 1220
    height: 640
    minimumWidth: 640
    minimumHeight: 300
    visible: true
    readonly property var doc: view.model
    property string pending: ""
    property bool closingApproved: false
    title: (doc.modified ? "*" : "") + (doc.fileUrl.toString() || qsTr("Untitled")) + " — FDSEdit"

    function requestAction(action) {
        pending = action
        if (doc.modified)
            confirmDialog.open()
        else
            proceed()
    }

    function proceed() {
        const action = pending
        pending = ""
        if (action === "new")
            doc.clear()
        else if (action === "open")
            openDialog.open()
        else if (action === "quit") {
            closingApproved = true
            window.close()
        }
    }

    function saveTo(url) {
        if (doc.save(url))
            proceed()
        else
            pending = ""
    }

    function save(asNew) {
        if (asNew || !doc.fileUrl.toString())
            saveDialog.open()
        else
            saveTo(doc.fileUrl)
    }

    onClosing: function(event) {
        if (!closingApproved && doc.modified) {
            event.accepted = false
            requestAction("quit")
        }
    }

    menuBar: MenuBar {
        Menu {
            title: qsTr("&File")
            Action {
                text: qsTr("&New")
                shortcut: StandardKey.New
                onTriggered: window.requestAction("new")
            }
            Action {
                text: qsTr("&Open...")
                shortcut: StandardKey.Open
                onTriggered: window.requestAction("open")
            }
            Action {
                text: qsTr("&Save")
                shortcut: StandardKey.Save
                onTriggered: window.save(false)
            }
            Action {
                text: qsTr("Save &As...")
                shortcut: "Ctrl+Shift+S"
                onTriggered: window.save(true)
            }
            MenuSeparator {}
            Action {
                text: qsTr("&Quit")
                shortcut: "Ctrl+Q"
                onTriggered: window.close()
            }
        }
    }

    SplitView {
        anchors.fill: parent
        MainView {
            id: view
            SplitView.preferredWidth: window.width * 0.48
            SplitView.minimumWidth: 260
        }
        Preview {
            SplitView.fillWidth: true
            SplitView.minimumWidth: 290
            document: view.document
        }
    }
    Connections {
        target: view.model
        function onError(message) {
            errorDialog.text = message
            errorDialog.open()
        }
    }

    FileDialog {
        id: openDialog
        currentFolder: StandardPaths.writableLocation(StandardPaths.DocumentsLocation)
        nameFilters: [qsTr("FDS files (*.fds)"), qsTr("All files (*)")]
        onAccepted: window.doc.load(selectedFile)
    }
    FileDialog {
        id: saveDialog
        fileMode: FileDialog.SaveFile
        defaultSuffix: "fds"
        nameFilters: openDialog.nameFilters
        currentFolder: openDialog.currentFolder
        onAccepted: window.saveTo(selectedFile)
        onRejected: window.pending = ""
    }
    MessageDialog {
        id: confirmDialog
        title: qsTr("Unsaved changes")
        text: qsTr("Save changes to the current document?")
        buttons: MessageDialog.Save | MessageDialog.Discard | MessageDialog.Cancel
        onButtonClicked: function(button, role) {
            if (button === MessageDialog.Save)
                window.save(false)
            else if (button === MessageDialog.Discard)
                window.proceed()
            else
                window.pending = ""
        }
    }
    MessageDialog {
        id: errorDialog
        title: qsTr("File error")
        buttons: MessageDialog.Ok
    }
}
