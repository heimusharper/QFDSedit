import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtCore
import QtQuick.Layouts

ApplicationWindow {
    id: window
    width: 1380
    height: 790
    minimumWidth: 860
    minimumHeight: 550
    visible: true
    palette.window: prefs.dark ? "#1d2b3a" : "#f2f3f5"
    palette.windowText: prefs.dark ? "#e3eef8" : "#172635"
    palette.text: prefs.dark ? "#e3eef8" : "#172635"
    palette.base: prefs.dark ? "#162230" : "#ffffff"
    palette.button: prefs.dark ? "#33485c" : "#e4e9ef"
    palette.buttonText: prefs.dark ? "#e3eef8" : "#172635"
    palette.highlight: prefs.dark ? "#237873" : "#176b86"
    palette.placeholderText: prefs.dark ? "#afc3d5" : "#516375"
    palette.highlightedText: "white"
    readonly property var doc: view.model
    property string pending: ""
    property string nextFile: ""
    property bool toolsVisible: true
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
        else if (action === "recent")
            doc.load(runner.url(nextFile))
        else if (action === "recover")
            doc.restoreDraft(nextFile)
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
        if (runner.running) {
            event.accepted = false
            closingApproved = false
            showRun = true
            errorDialog.text = qsTr("Stop the simulation before closing the editor.")
            errorDialog.open()
            return
        }
        if (!closingApproved && doc.modified) {
            event.accepted = false
            requestAction("quit")
        } else {
            preview.storeView()
            doc.discardDraft()
        }
    }

    Component.onCompleted: {
        doc.setNight(prefs.dark)
        treeOpen = layoutSettings.treeOpen
        toolsVisible = layoutSettings.toolsVisible
        if (doc.drafts.length) Qt.callLater(function() { recovery.open() })
        if (startupFile.toString().length)
            Qt.callLater(function() { doc.load(startupFile) })
    }

    Settings {
        id: layoutSettings
        category: "layout"
        property bool treeOpen: false
        property bool toolsVisible: true
    }
    Component.onDestruction: {
        layoutSettings.treeOpen = treeOpen
        layoutSettings.toolsVisible = toolsVisible
    }
    Connections {
        target: window.doc
        function onFileUrlChanged() {
            prefs.remember(window.doc.fileUrl)
            preview.pendingView = prefs.loadView(window.doc.fileUrl)
            if (preview.current) Qt.callLater(preview.restoreView)
        }
    }
    MessageDialog {
        id: recovery
        title: qsTr("Recover draft")
        text: qsTr("An unsaved draft was found. Open it as a new document? You can also restore it later from File.")
        buttons: MessageDialog.Yes | MessageDialog.No
        onButtonClicked: button => {
            if (button === MessageDialog.Yes && window.doc.drafts.length) {
                window.nextFile = window.doc.drafts[0]
                window.requestAction("recover")
            }
        }
    }
    Connections {
        target: prefs
        function onDarkChanged() { window.doc.setNight(prefs.dark) }
    }
    property var checks: ({})
    readonly property int checkedCount: Object.keys(checks).length
    readonly property bool actionable: preview.current && (checkedCount > 0 || !!preview.selected)
    function toggleEntries(entries) {
        if (!preview.current) return
        const next = Object.assign({}, checks)
        const remove = entries.every(o => !!next[o.start])
        for (const o of entries) {
            if (remove) delete next[o.start]
            else next[o.start] = true
        }
        checks = next
    }
    function operate(action) {
        if (action !== "create" && !actionable) return
        const entries = action === "create" ? [] : checkedCount
                      ? preview.objects.filter(o => !!checks[o.start]) : [preview.selected]
        objectAction.begin(action, entries)
    }
    ObjectAction {
        id: objectAction
        objectName: "actionDialog"
        documentModel: window.doc
        onCompleted: (start, end) => {
            window.checks = ({})
            view.selectRecord(start, end)
            if (end > start) preview.trackEdit(start)
        }
    }
    readonly property var details: preview.selected && doc
        ? doc.inspect(preview.selected.start, preview.selected.end) : ({})
    function editCurrent() {
        if (details.values) {
            coordinates.edit(details)
        } else {
            errorDialog.text = qsTr("Choose an object with a single XB or XYZ field.")
            errorDialog.open()
        }
    }
    CoordinateDialog {
        id: coordinates
        objectName: "coordinates"
        documentModel: window.doc
        onApplied: (start, end) => {
            view.selectRecord(start, end)
            preview.trackEdit(start)
        }
    }
    property bool treeOpen: false
    function openTree(mode) {
        treeOpen = true
        tree.filterBy(mode)
    }
    property bool showIssues: false
    property bool showRun: false
    onShowRunChanged: if (showRun) showIssues = false
    onShowIssuesChanged: {
        if (showIssues) showRun = false
        else preview.diagnosticColors = ({})
    }
    function requestRun() {
        showRun = true
        runPanel.graph = false
        if (!runner.settings.fds) runSettings.open()
        else runConfirm.open()
    }
    Materials {
        id: materialPanel
        objectName: "materials"
        documentModel: window.doc
        onApplied: pos => view.jump(window.doc.lineAt(pos))
    }
    RunSettings { id: runSettings; objectName: "runSettings" }
    Connections {
        target: runner
        function onError(message) {
            errorDialog.text = message
            errorDialog.open()
        }
    }
    MessageDialog {
        id: runConfirm
        title: qsTr("Start FDS")
        text: qsTr("Start %1 process(es) × %2 OpenMP thread(s)? A copy including unsaved edits runs in a new folder. External files are not copied.").arg(runner.settings.ranks).arg(runner.settings.threads)
        buttons: MessageDialog.Yes | MessageDialog.No
        onButtonClicked: button => { if (button === MessageDialog.Yes) runner.start(window.doc.snapshot()) }
    }
    MessageDialog {
        id: forceDialog
        title: qsTr("Force stop")
        text: qsTr("Kill the local process group now? Results may be incomplete.")
        buttons: MessageDialog.Yes | MessageDialog.No
        onButtonClicked: button => { if (button === MessageDialog.Yes) runner.terminate() }
    }
    function openSearch(replace) {
        search.visible = true
        search.replacing = replace
        view.result = ""
        if (view.selection && !view.selection.includes("\n"))
            query.text = view.selection
        query.forceActiveFocus()
        query.selectAll()
    }
    function closeSearch() {
        search.visible = false
        view.focusEditor()
    }
    Shortcut { sequence: "F3"; onActivated: view.find(query.text, false) }
    Shortcut { sequence: "Shift+F3"; onActivated: view.find(query.text, true) }
    Shortcut { sequence: "Escape"; enabled: search.visible && !view.activeFocus; onActivated: window.closeSearch() }
    header: ToolBar {
        id: search
        visible: false
        property bool replacing: false
        implicitHeight: 40
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 8
            anchors.rightMargin: 6
            spacing: 4
            TextField {
                id: query
                objectName: "query"
                Layout.fillWidth: true
                Layout.preferredWidth: 170
                Layout.minimumWidth: 60
                placeholderText: qsTr("Find (Aa)")
                onTextChanged: view.result = ""
                onAccepted: view.find(text, false)
            }
            ToolButton { text: "↑"; enabled: query.length; onClicked: view.find(query.text, true) }
            ToolButton { text: "↓"; enabled: query.length; onClicked: view.find(query.text, false) }
            TextField {
                id: replacement
                visible: search.replacing
                Layout.fillWidth: true
                Layout.minimumWidth: 60
                Layout.preferredWidth: 170
                placeholderText: qsTr("Replace with")
                onAccepted: view.replaceOne(query.text, text)
            }
            ToolButton {
                text: qsTr("Replace")
                enabled: query.length
                visible: search.replacing
                onClicked: view.replaceOne(query.text, replacement.text)
            }
            ToolButton {
                text: qsTr("All")
                enabled: query.length
                visible: search.replacing
                onClicked: view.replaceEvery(query.text, replacement.text)
            }
            Label { text: view.result; visible: text.length > 0 }
            ToolButton { text: "✕"; onClicked: window.closeSearch() }
        }
    }
    footer: Rectangle {
        color: (prefs.dark ? "#233749" : "#eaf0f6")
        implicitHeight: 32 + (window.showRun ? Math.min(290, window.height * 0.36) : window.showIssues ? Math.min(132, window.height * 0.26) : 0)
        RowLayout {
            width: parent.width
            height: 32
            ToolButton {
                text: (window.showIssues ? "▾  " : "▸  ") + qsTr("Diagnostics (%1)").arg(preview.issues.length)
                onClicked: window.showIssues = !window.showIssues
                contentItem: Text {
                    text: parent.text
                    color: preview.issues.length ? (prefs.dark ? "#ffb77a" : "#99470a") : (prefs.dark ? "#e0ebf9" : "#254864")
                    verticalAlignment: Text.AlignVCenter
                }
            }
            ToolButton {
                text: qsTr("Simulation") + " · " + runner.state
                onClicked: window.showRun = !window.showRun
            }
            Item { Layout.fillWidth: true }
            Text { text: qsTr("Ctrl+Space  ·  Complete"); color: (prefs.dark ? "#a8c0d3" : "#4b6479"); visible: window.width > 760 }
            Text { text: qsTr("     Ln %1    Col %2     UTF-8     ").arg(view.line).arg(view.column); color: (prefs.dark ? "#e0ebf9" : "#254864") }
        }
        RunPanel {
            id: runPanel
            objectName: "runPanel"
            visible: window.showRun
            anchors.fill: parent
            anchors.topMargin: 32
            onRunRequested: window.requestRun()
            onSettingsRequested: runSettings.open()
            onForceRequested: forceDialog.open()
        }
        Diagnostics {
            id: issues
            objectName: "diagnostics"
            visible: window.showIssues
            anchors.fill: parent
            anchors.topMargin: 32
            entries: preview.issues
            current: preview.current
            onNavigate: entry => {
                if (!preview.current) return
                window.checks = ({})
                preview.inspectedPair = null
                const item = preview.objects.find(o => o.start === entry.start)
                if (item) preview.locate(item)
                else if (entry.related.length === 1) {
                    const linked = preview.objects.find(o => o.start === entry.related[0])
                    if (linked) preview.locate(linked, true)
                }
                if (!item || item.line !== entry.line) view.jump(entry.line)
                preview.highlightDiagnostic(entry)
                view.centerDiagnostic()
            }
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
            Menu {
                id: recentMenu
                title: qsTr("Recent files")
                enabled: prefs.recent.length>0
                Instantiator {
                    model: prefs.recent
                    delegate: MenuItem {
                        required property string modelData
                        text: modelData.split("/").pop().replace(/&/g,"&&")
                        ToolTip.visible: hovered
                        ToolTip.text: modelData
                        onTriggered: { window.nextFile = modelData; window.requestAction("recent") }
                    }
                    onObjectAdded: (i,o) => recentMenu.insertItem(i,o)
                    onObjectRemoved: (i,o) => recentMenu.removeItem(o)
                }
                MenuSeparator {}
                Action { text: qsTr("Clear history"); onTriggered: prefs.clearRecent() }
            }
            Menu {
                id: draftMenu
                title: qsTr("Recover draft")
                enabled: window.doc.drafts.length>0
                Instantiator {
                    model: window.doc.drafts
                    delegate: MenuItem {
                        required property string modelData
                        text: modelData.split("/").pop()
                        onTriggered: { window.nextFile = modelData; window.requestAction("recover") }
                    }
                    onObjectAdded: (i,o) => draftMenu.insertItem(i,o)
                    onObjectRemoved: (i,o) => draftMenu.removeItem(o)
                }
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
        Menu {
            title: qsTr("&Edit")
            Action { text: qsTr("Undo"); shortcut: "Ctrl+Z"; enabled: view.canUndo; onTriggered: view.undo() }
            Action { text: qsTr("Redo"); shortcut: "Ctrl+Y"; enabled: view.canRedo; onTriggered: view.redo() }
            MenuSeparator {}
            Action { text: qsTr("Find…"); shortcut: StandardKey.Find; onTriggered: window.openSearch(false) }
            Action { text: qsTr("Replace…"); shortcut: "Ctrl+H"; onTriggered: window.openSearch(true) }
            Action { text: qsTr("Complete"); onTriggered: { view.focusEditor(); view.suggest() } }
            Action { text: qsTr("Next diagnostic"); shortcut: "F9"; onTriggered: { window.showIssues = true; issues.advance(1) } }
            Action { text: qsTr("Previous diagnostic"); shortcut: "Shift+F9"; onTriggered: { window.showIssues = true; issues.advance(-1) } }
            Action { text: qsTr("Diagnostics"); shortcut: "Ctrl+Shift+M"; onTriggered: window.showIssues = !window.showIssues }
        }
        Menu {
            title: qsTr("&Model")
            Action { text: qsTr("Materials and surfaces…"); shortcut: "Ctrl+M"; onTriggered: materialPanel.begin(view.cursor) }
            Action { text: qsTr("New object…"); shortcut: "Ctrl+Shift+N"; onTriggered: window.operate("create") }
            Action { text: qsTr("Resize faces"); shortcut: "F7"; onTriggered: preview.tool("Resize") }
            Action { text: qsTr("Move selection…"); shortcut: "Ctrl+Shift+G"; enabled: window.actionable; onTriggered: window.operate("move") }
            Action { text: qsTr("Duplicate selection…"); shortcut: "Ctrl+D"; enabled: window.actionable; onTriggered: window.operate("duplicate") }
            Action { text: qsTr("Delete selection…"); enabled: window.actionable; onTriggered: window.operate("delete") }
            Action { text: qsTr("Clear selection"); enabled: window.checkedCount > 0; onTriggered: window.checks = ({}) }
            MenuSeparator {}
            Action { text: qsTr("Object properties…"); shortcut: "F6"; enabled: !!preview.selected; onTriggered: window.editCurrent() }
            Action { text: qsTr("Objects"); shortcut: "F4"; onTriggered: window.treeOpen = !window.treeOpen }
            Action { text: qsTr("Fire sources"); shortcut: "Ctrl+1"; onTriggered: window.openTree(1) }
            Action { text: qsTr("Devices"); shortcut: "Ctrl+2"; onTriggered: window.openTree(2) }
            Action { text: qsTr("Measure XY"); onTriggered: preview.tool("Ruler") }
            Action { text: qsTr("Draw obstacle"); onTriggered: preview.tool("Draw") }
            Action { text: qsTr("Check overlaps…"); shortcut: "Ctrl+Shift+I"; onTriggered: preview.checkOverlaps() }
            Action { text: qsTr("Top view"); shortcut: "Ctrl+T"; onTriggered: preview.topView() }
        }
        Menu {
            title: qsTr("Simulation")
            Action { text: qsTr("Run…"); shortcut: "F5"; enabled: !runner.running; onTriggered: window.requestRun() }
            Action { text: qsTr("Stop"); shortcut: "Shift+F5"; enabled: runner.running && !runner.stopping; onTriggered: runner.stop() }
            Action { text: qsTr("Show panel"); shortcut: "F8"; checkable: true; checked: window.showRun; onTriggered: window.showRun = !window.showRun }
            Action { text: qsTr("Open CSV…"); onTriggered: { window.showRun = true; runPanel.readCsv() } }
            Action { text: qsTr("Monitor demo (30 s)"); enabled: !runner.running; onTriggered: { window.showRun = true; runPanel.monitorDemo() } }
            Action { text: qsTr("Demo chart"); onTriggered: { window.showRun = true; runPanel.demo() } }
            Action { text: qsTr("Open in Smokeview…"); onTriggered: runPanel.openViewer() }
            Action { text: qsTr("Settings…"); onTriggered: runSettings.open() }
        }
        Menu {
            title: qsTr("&View")
            Action { text: qsTr("Dark theme"); checkable: true; checked: prefs.dark; onTriggered: prefs.dark = !prefs.dark }
            Action { text: qsTr("Object tree"); checkable: true; checked: window.treeOpen; onTriggered: window.treeOpen = !window.treeOpen }
            Action { text: qsTr("3D toolbar"); checkable: true; checked: window.toolsVisible; onTriggered: window.toolsVisible = !window.toolsVisible }
        }
        Menu {
            objectName: "languageMenu"
            title: qsTr("Language")
            ActionGroup { id: languages; exclusive: true }
            Action { objectName: "langSystem"; text: qsTr("System (%1)").arg(prefs.systemName); ActionGroup.group: languages; checkable: true; checked: prefs.language === "system"; onTriggered: prefs.language = "system" }
            Action { objectName: "langRu"; text: "Русский"; ActionGroup.group: languages; checkable: true; checked: prefs.language === "ru"; onTriggered: prefs.language = "ru" }
            Action { objectName: "langEn"; text: "English"; ActionGroup.group: languages; checkable: true; checked: prefs.language === "en"; onTriggered: prefs.language = "en" }
        }
    }

    SplitView {
        anchors.fill: parent
        Objects {
            id: tree
            objectName: "tree"
            visible: window.treeOpen
            SplitView.preferredWidth: 228
            SplitView.minimumWidth: 201
            checks: window.checks
            actionable: window.actionable
            onToggleEntries: entries => window.toggleEntries(entries)
            onOperate: action => window.operate(action)
            onClearChecks: window.checks = ({})
            details: window.details
            onEditRequested: window.editCurrent()
            objects: preview.objects
            cursor: view.cursor
            onChosen: entry => {
                window.checks = ({})
                preview.locate(entry)
            }
        }
        MainView {
            id: view
            objectName: "view"
            SplitView.preferredWidth: window.width * (window.treeOpen ? 0.32 : 0.43)
            SplitView.minimumWidth: 260
        }
        Preview {
            id: preview
            objectName: "preview"
            toolsVisible: window.toolsVisible
            viewUrl: window.doc.fileUrl
            resizeRecord: resizing && !window.checkedCount ? window.details : ({})
            onResizeFace: (record, index, value) => {
                const values = Array.from(record.values)
                const end = record.end + value.length - values[index].length
                values[index] = value
                const error = window.doc.applyCoordinates(record, values)
                if (error) {
                    errorDialog.text = error
                    errorDialog.open()
                } else {
                    view.selectRecord(record.start, end)
                    preview.trackEdit(record.start)
                }
            }
            onEditRequested: window.editCurrent()
            checks: window.checks
            onCurrentChanged: if (!current) window.checks = ({})
            onToggleEntry: entry => {
                window.treeOpen = true
                window.toggleEntries([entry])
            }
            onDrawBox: bounds => {
                window.operate("create")
                objectAction.preset(bounds)
            }
            onShiftObjects: offset => {
                if (!window.actionable) return
                window.operate("move")
                objectAction.preset(offset)
            }
            onClearChecks: window.checks = ({})
            onHighlightPair: (a,b) => window.toggleEntries([a,b])
            onToggleTree: window.treeOpen = !window.treeOpen
            SplitView.fillWidth: true
            SplitView.minimumWidth: 372
            document: view.document
            cursor: view.cursor
            onPicked: (start, end) => {
                window.checks = ({})
                view.selectRecord(start, end)
            }
        }
    }
    Connections {
        target: view.model
        function onReplaceText(text) {
            preview.storeView()
            preview.reset()
            tree.filterBy(0)
        }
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
        title: qsTr("QFDSedit")
        buttons: MessageDialog.Ok
    }
}
