import QtQuick
import QtQuick.Controls
import FDSEdit

ScrollView {
    id: view
    property alias model: model
    property alias document: editor.textDocument
    clip: true
    background: Rectangle { color: "#fafbfd" }

    FDSRoot {
        id: model
        onReplaceText: function(text) {
            editor.text = text
            editor.cursorPosition = 0
            editor.forceActiveFocus()
        }
    }

    TextArea {
        id: editor
        focus: true
        padding: 14
        font.family: "Consolas"
        font.pointSize: 12
        color: "#202938"
        selectionColor: "#bcdcff"
        selectedTextColor: "#101828"
        background: null
        wrapMode: TextEdit.NoWrap
        textFormat: TextEdit.PlainText
        selectByMouse: true
        Component.onCompleted: model.attach(textDocument)
    }
}
