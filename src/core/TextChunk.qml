import QtQuick

Item {
    id: chunk

    required property int index
    required property TextFile textFile
    required property LineNumberGutter gutter
    required property MatchHighlights highlights
    required property TextLinkOverlay linkOverlay
    required property bool dark
    required property bool wrapLines
    required property real tabStopDistance
    required property real textLeft
    readonly property TextEdit edit: chunkText

    signal textReplaced

    height: chunkText.implicitHeight

    Component.onCompleted: {
        const firstLine = chunk.index * chunk.textFile.chunkSize + 1;
        chunk.gutter.registerPiece(chunk.index, chunkText, chunkText.textDocument, firstLine);
        chunk.highlights.registerPiece(chunk.index, chunkText, chunkText.textDocument, firstLine);
        chunk.linkOverlay.registerPiece(chunk.index, chunkText, chunkText.textDocument, firstLine);
    }
    Component.onDestruction: {
        chunk.gutter.unregisterPiece(chunk.index, chunkText);
        chunk.highlights.unregisterPiece(chunk.index, chunkText);
        chunk.linkOverlay.unregisterPiece(chunk.index, chunkText);
    }

    TextEdit {
        id: chunkText

        x: chunk.textLeft
        width: Math.ceil(chunk.width - chunk.textLeft - Metrics.margin)
        font: chunk.textFile.font
        color: chunk.palette.text
        selectionColor: chunk.palette.highlight
        selectedTextColor: chunk.palette.highlightedText
        textFormat: TextEdit.PlainText
        wrapMode: chunk.wrapLines ? TextEdit.WrapAtWordBoundaryOrAnywhere : TextEdit.NoWrap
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
            onApplied: {
                chunk.textReplaced();
                chunk.gutter.invalidate();
                chunk.highlights.invalidate();
                chunk.linkOverlay.invalidate();
            }
        }
    }
}
