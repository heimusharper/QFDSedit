import QtQuick
import QtQuick.Controls
import FDSEdit

Item {
    id: view
    property alias model: model
    property alias document: editor.textDocument
    property alias cursor: editor.cursorPosition
    property alias selection: editor.selectedText
    readonly property bool canUndo: editor.canUndo
    readonly property bool canRedo: editor.canRedo
    function undo() { editor.undo(); reveal() }
    function redo() { editor.redo(); reveal() }
    property int line: 1
    property int column: 1
    function updatePosition() {
        line = Math.max(1, model.lineAt(cursor))
        column = cursor - Math.max(0, model.lineStart(line)) + 1
    }
    function reveal() {
        const rect = editor.cursorRectangle
        const flick = scroll.contentItem
        if (rect.y < flick.contentY || rect.y + rect.height > flick.contentY + flick.height)
            flick.contentY = Math.max(0, Math.min(rect.y - flick.height / 3, flick.contentHeight - flick.height))
        if (rect.x < flick.contentX || rect.x + rect.width > flick.contentX + flick.width)
            flick.contentX = Math.max(0, Math.min(rect.x - flick.width / 2, flick.contentWidth - flick.width))
    }
    function centerDiagnostic() {
        centerLine.position = editor.cursorPosition
        centerLine.restart()
    }
    Timer {
        id: centerLine
        property int position
        interval: 45
        onTriggered: {
            if (editor.cursorPosition !== position) return
            const flick = scroll.contentItem
            flick.contentY = Math.max(0, Math.min(editor.cursorRectangle.y - flick.height/3,
                                                  flick.contentHeight - flick.height))
            view.reveal()
        }
    }
    property string result: ""
    function focusEditor() { editor.forceActiveFocus() }
    function selectRecord(start, end) {
        if (start < 0 || end > editor.length)
            return
        focusEditor()
        editor.select(end, start)
    }
    function jump(number) {
        const pos = model.lineStart(number)
        if (pos >= 0) {
            focusEditor()
            editor.cursorPosition = pos
            Qt.callLater(view.reveal)
        }
    }
    function find(query, backward) {
        if (!query.length)
            return false
        const text = editor.text
        const limit = editor.selectionStart - query.length
        let i = backward ? (limit < 0 ? -1 : text.lastIndexOf(query, limit))
                         : text.indexOf(query, editor.selectionEnd)
        if (i < 0)
            i = backward ? text.lastIndexOf(query) : text.indexOf(query)
        result = i < 0 ? qsTr("No match") : ""
        if (i < 0)
            return false
        editor.select(i, i + query.length)
        reveal()
        return true
    }
    function replaceOne(query, replacement) {
        if (!query.length)
            return
        if (selection === query)
            cursor = model.replaceRange(editor.selectionStart, editor.selectionEnd, replacement)
        find(query, false)
    }
    function replaceEvery(query, replacement) {
        result = qsTr("Replaced %1").arg(model.replaceAll(query, replacement))
    }
    function suggest() {
        const data = model.complete(cursor)
        if (!data.choices || !data.choices.length || editor.selectionStart !== editor.selectionEnd) {
            hints.close()
            return
        }
        hints.dataSet = data
        choices.currentIndex = 0
        hints.open()
    }
    function acceptHint(index) {
        const data = hints.dataSet
        hints.close()
        if (index >= 0 && index < data.choices.length)
            cursor = model.replaceRange(data.start, data.end, data.choices[index])
        focusEditor()
    }
    FDSRoot {
        id: model
        onReplaceText: function(text) {
            editor.text = text
            editor.cursorPosition = 0
            editor.forceActiveFocus()
            view.result = ""
        }
    }
    Rectangle {
        id: gutter
        width: Math.max(43, String(editor.lineCount).length * 11 + 20)
        height: parent.height
        color: (prefs.dark ? "#233749" : "#eaf0f6")
        clip: true
        readonly property real offset: scroll.contentItem.contentY
        readonly property real step: Math.max(1, editor.cursorRectangle.height)
        readonly property int first: Math.max(0, Math.floor((offset - editor.topPadding) / step))
        Repeater {
            model: Math.min(editor.lineCount, Math.ceil(gutter.height / gutter.step) + 2)
            Text {
                required property int index
                readonly property int number: gutter.first + index + 1
                visible: number <= editor.lineCount
                y: editor.topPadding + (number - 1) * gutter.step - gutter.offset
                width: gutter.width - 10
                height: gutter.step
                horizontalAlignment: Text.AlignRight
                verticalAlignment: Text.AlignVCenter
                font: editor.font
                text: number
                color: number === view.line ? (prefs.dark ? "#7ddad1" : "#005bad") : (prefs.dark ? "#a8c0d3" : "#748497")
                MouseArea {
                    anchors.fill: parent
                    onClicked: view.jump(parent.number)
                }
            }
        }
    }
    ScrollView {
        id: scroll
        anchors.fill: parent
        anchors.leftMargin: gutter.width
        clip: true
        background: Rectangle { color: (prefs.dark ? "#172636" : "#fafbfd") }
        TextArea {
            id: editor
            objectName: "editor"
            focus: true
            padding: 14
            leftPadding: 10
            font.family: "monospace"
            font.pointSize: 12
            color: (prefs.dark ? "#e0ebf9" : "#202938")
            selectionColor: "#bcdcff"
            selectedTextColor: "#101828"
            background: null
            wrapMode: TextEdit.NoWrap
            textFormat: TextEdit.PlainText
            selectByMouse: true
            persistentSelection: true
            Component.onCompleted: {
                model.attach(textDocument)
                view.updatePosition()
            }
            onTextChanged: Qt.callLater(view.updatePosition)
            onCursorPositionChanged: {
                hints.close()
                view.updatePosition()
            }
            onActiveFocusChanged: if (!activeFocus) hints.close()
            Keys.onPressed: function(event) {
                if (event.key === Qt.Key_Space && (event.modifiers & Qt.ControlModifier)) {
                    view.suggest()
                    event.accepted = true
                    return
                }
                if (hints.visible) {
                    if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) {
                        choices.currentIndex = (choices.currentIndex + choices.count +
                            (event.key === Qt.Key_Down ? 1 : -1)) % choices.count
                        event.accepted = true
                        return
                    }
                    if ([Qt.Key_Tab, Qt.Key_Return, Qt.Key_Enter].includes(event.key)) {
                        view.acceptHint(choices.currentIndex)
                        event.accepted = true
                        return
                    }
                    if (event.key === Qt.Key_Escape) {
                        hints.close()
                        event.accepted = true
                        return
                    }
                }
                if (!(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
                    && /^[a-zA-Z_&]$/.test(event.text))
                    Qt.callLater(function() {
                        if (editor.activeFocus && /(?:&\w*|\b[A-Za-z_]{2,})$/.test(
                                editor.getText(Math.max(0, view.cursor - 32), view.cursor)))
                            view.suggest()
                    })
            }
        }
    }
    Popup {
        id: hints
        property var dataSet: ({choices: []})
        focus: false
        width: Math.min(214, view.width)
        height: Math.min(190, choices.count * 27 + 8, view.height)
        padding: 4
        x: Math.max(0, Math.min(view.width - width, gutter.width + editor.cursorRectangle.x - scroll.contentItem.contentX))
        readonly property real top: editor.cursorRectangle.y - scroll.contentItem.contentY
        y: top + gutter.step + height > view.height ? Math.max(0, top - height) : top + gutter.step
        background: Rectangle { color: "#ffffff"; radius: 5; border.color: "#a9bdcf" }
        contentItem: ListView {
            id: choices
            clip: true
            model: hints.dataSet.choices
            delegate: Rectangle {
                required property int index
                required property string modelData
                width: choices.width
                height: 27
                color: index === choices.currentIndex ? "#dceeff" : "transparent"
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    x: 7
                    text: parent.modelData
                    color: "#184665"
                    font.family: "monospace"
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: view.acceptHint(parent.index)
                }
            }
        }
    }
}
