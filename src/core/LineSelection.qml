import QtQml

QtObject {
    id: selection

    property SelectableLine line: null

    function selectedText(): string {
        return selection.line !== null ? selection.line.selectedContent() : "";
    }

    function claim(line: SelectableLine) {
        if (selection.line !== null && selection.line !== line) {
            selection.line.deselect();
        }
        selection.line = line;
    }
}
