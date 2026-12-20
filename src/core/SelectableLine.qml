import QtQuick

TextEdit {
    id: line

    required property LineSelection selection
    property string content
    property bool elided: false

    function contentPosition(position: int): int {
        let shared = 0;
        while (shared < position && line.text[shared] === line.content[shared]) {
            shared++;
        }
        return shared === position ? position : position + line.content.length - line.text.length;
    }

    function selectedContent(): string {
        return line.content.slice(line.contentPosition(line.selectionStart), line.contentPosition(line.selectionEnd));
    }

    color: line.palette.windowText
    selectionColor: line.palette.highlight
    selectedTextColor: line.palette.highlightedText
    textFormat: TextEdit.PlainText
    readOnly: true
    selectByMouse: true
    activeFocusOnPress: false
    text: line.elided ? metrics.elidedText : line.content
    onSelectedTextChanged: {
        if (line.selectedText !== "") {
            line.selection.claim(line, line.selectedContent());
        } else {
            line.selection.release(line);
        }
    }

    TextMetrics {
        id: metrics

        font: line.font
        elide: Text.ElideMiddle
        elideWidth: line.elided ? line.width : 0
        text: line.elided ? line.content : ""
    }

    TapHandler {
        id: taps

        acceptedButtons: Qt.LeftButton
        onTapped: (eventPoint, button) => {
            if (taps.tapCount === 3) {
                line.selectAll();
            }
        }
    }
}
