import QtQuick

QtObject {
    id: selection

    property TextEdit line: null
    property string content

    function selectedText(): string {
        return selection.line !== null ? selection.content : "";
    }

    function claim(line: TextEdit, content: string) {
        if (selection.line !== null && selection.line !== line) {
            selection.line.deselect();
        }
        selection.line = line;
        selection.content = content;
    }

    function release(line: TextEdit) {
        if (selection.line === line) {
            selection.line = null;
            selection.content = "";
        }
    }
}
