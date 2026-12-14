import QtQuick

Item {
    id: chunk

    required property int index
    required property TextFile textFile
    required property bool dark
    required property real tabStopDistance
    readonly property TextEdit edit: chunkText

    signal textReplaced

    height: chunkText.implicitHeight

    TextEdit {
        id: chunkText

        x: Metrics.textPaddingX
        width: Math.ceil(chunk.width - Metrics.textPaddingX - Metrics.margin)
        font: chunk.textFile.fixedFont
        color: chunk.palette.text
        selectionColor: chunk.palette.highlight
        selectedTextColor: chunk.palette.highlightedText
        textFormat: TextEdit.PlainText
        wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
        tabStopDistance: chunk.tabStopDistance
        readOnly: true
        selectByMouse: false
        activeFocusOnPress: false
        persistentSelection: true

        TextHighlighter {
            document: chunkText.textDocument
            textFile: chunk.textFile
            dark: chunk.dark
            chunkIndex: chunk.index
            onApplied: chunk.textReplaced()
        }
    }
}
