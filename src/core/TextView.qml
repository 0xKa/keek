pragma ComponentBehavior: Bound

import QtQuick

PreviewView {
    id: view

    readonly property bool dark: palette.base.hslLightness < 0.5
    readonly property Flickable activeFlickable: file.chunked ? chunkList : flickable
    property int anchorPiece: -1
    property int anchorPosition: 0
    property int cursorPiece: -1
    property int cursorPosition: 0
    readonly property bool anchorFirst: view.anchorPiece < view.cursorPiece || (view.anchorPiece === view.cursorPiece && view.anchorPosition <= view.cursorPosition)
    readonly property int startPiece: view.anchorFirst ? view.anchorPiece : view.cursorPiece
    readonly property int startPosition: view.anchorFirst ? view.anchorPosition : view.cursorPosition
    readonly property int endPiece: view.anchorFirst ? view.cursorPiece : view.anchorPiece
    readonly property int endPosition: view.anchorFirst ? view.cursorPosition : view.anchorPosition
    readonly property bool hasSelection: view.anchorPiece >= 0 && (view.startPiece !== view.endPiece || view.startPosition !== view.endPosition)

    function selectedText(): string {
        return view.hasSelection ? file.textBetween(view.startPiece, view.startPosition, view.endPiece, view.endPosition) : "";
    }

    function selectionIn(piece: int): point {
        if (!view.hasSelection || piece < view.startPiece || piece > view.endPiece) {
            return Qt.point(0, 0);
        }
        return Qt.point(piece === view.startPiece ? view.startPosition : 0, piece === view.endPiece ? view.endPosition : -1);
    }

    function selectAll() {
        const last = file.pieceCount - 1;
        if (last < 0) {
            return;
        }
        view.anchorPiece = 0;
        view.anchorPosition = 0;
        view.cursorPiece = last;
        view.cursorPosition = file.pieceLength(last);
    }

    function pieceAt(y: real): int {
        if (!file.chunked) {
            return 0;
        }
        const chunk = chunkList.itemAt(chunkList.width / 2, chunkList.contentY + y) as TextChunk;
        if (chunk !== null) {
            return chunk.index;
        }
        return y < chunkList.height / 2 ? 0 : chunkList.count - 1;
    }

    function editFor(piece: int): TextEdit {
        if (!file.chunked) {
            return textEdit;
        }
        const chunk = chunkList.itemAtIndex(piece) as TextChunk;
        return chunk !== null ? chunk.edit : null;
    }

    function moveCursor(x: real, y: real, extend: bool): bool {
        const inside = Math.max(0, Math.min(view.activeFlickable.height - 1, y));
        const piece = view.pieceAt(inside);
        const edit = view.editFor(piece);
        if (edit === null) {
            return false;
        }
        const point = edit.mapFromItem(view, x, inside);
        view.cursorPiece = piece;
        view.cursorPosition = edit.positionAt(point.x, point.y);
        if (!extend) {
            view.anchorPiece = view.cursorPiece;
            view.anchorPosition = view.cursorPosition;
        }
        return true;
    }

    function selectWordAt(x: real, y: real) {
        if (!view.moveCursor(x, y, false)) {
            return;
        }
        const edit = view.editFor(view.cursorPiece);
        edit.cursorPosition = view.cursorPosition;
        edit.selectWord();
        const start = edit.selectionStart;
        const end = edit.selectionEnd;
        view.anchorPosition = start;
        view.cursorPosition = end;
    }

    function selectLineAt(x: real, y: real) {
        if (!view.moveCursor(x, y, false)) {
            return;
        }
        const piece = view.cursorPiece;
        const line = file.lineAt(piece, view.cursorPosition);
        view.anchorPosition = line.x;
        if (line.y >= file.pieceLength(piece) && piece < file.pieceCount - 1) {
            view.cursorPiece = piece + 1;
            view.cursorPosition = 0;
        } else {
            view.cursorPosition = line.y;
        }
    }

    function showSelection(edit: TextEdit, range: point) {
        const length = edit.length;
        const from = Math.min(range.x, length);
        const to = range.y < 0 ? length : Math.min(range.y, length);
        if (from >= to) {
            if (edit.selectionStart !== edit.selectionEnd) {
                edit.deselect();
            }
        } else if (edit.selectionStart !== from || edit.selectionEnd !== to) {
            edit.select(from, to);
        }
    }

    ready: file.ready
    error: file.error
    preferredWidth: Math.min(file.columns, Metrics.textColumns) * metrics.averageCharacterWidth + Metrics.textPaddingX + Metrics.margin
    preferredHeight: (file.chunked ? file.lineCount * metrics.lineSpacing + Metrics.textPaddingY * 2 : flickable.contentHeight) + (noticeBar.visible ? noticeBar.height : 0)

    Keys.onPressed: event => {
        if (event.matches(StandardKey.SelectAll)) {
            view.selectAll();
            event.accepted = true;
            return;
        }
        event.accepted = scroller.handle(event);
    }

    KeyScroller {
        id: scroller

        flickable: view.activeFlickable
        lineStep: metrics.lineSpacing * Metrics.linesPerScrollStep
        pageOverlap: metrics.lineSpacing * Metrics.linesKeptOnPageScroll
    }

    TextFile {
        id: file

        source: view.source
        tabWidth: Metrics.tabWidthInCharacters
    }

    FontMetrics {
        id: metrics

        font: file.fixedFont
    }

    Rectangle {
        anchors.fill: parent
        color: view.palette.base
    }

    Flickable {
        id: flickable

        anchors.fill: parent
        anchors.bottomMargin: noticeBar.visible ? noticeBar.height : 0
        contentWidth: width
        contentHeight: textEdit.height + Metrics.textPaddingY * 2
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        visible: !file.chunked

        TextEdit {
            id: textEdit

            readonly property point selectionRange: view.selectionIn(0)

            x: Metrics.textPaddingX
            y: Metrics.textPaddingY
            width: Math.ceil(flickable.width - Metrics.textPaddingX - Metrics.margin)
            font: file.fixedFont
            color: view.palette.text
            selectionColor: view.palette.highlight
            selectedTextColor: view.palette.highlightedText
            textFormat: TextEdit.PlainText
            wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
            tabStopDistance: metrics.averageCharacterWidth * Metrics.tabWidthInCharacters
            readOnly: true
            selectByMouse: false
            activeFocusOnPress: false
            persistentSelection: true
            onSelectionRangeChanged: view.showSelection(textEdit, textEdit.selectionRange)
        }
    }

    ListView {
        id: chunkList

        anchors.fill: parent
        anchors.bottomMargin: noticeBar.visible ? noticeBar.height : 0
        topMargin: Metrics.textPaddingY
        bottomMargin: Metrics.textPaddingY
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        visible: file.chunked
        model: file.chunked ? file.chunkCount : 0

        delegate: TextChunk {
            id: chunk

            readonly property point selectionRange: view.selectionIn(chunk.index)

            width: chunkList.width
            textFile: file
            dark: view.dark
            tabStopDistance: metrics.averageCharacterWidth * Metrics.tabWidthInCharacters
            onSelectionRangeChanged: view.showSelection(chunk.edit, chunk.selectionRange)
            onTextReplaced: view.showSelection(chunk.edit, chunk.selectionRange)
        }
    }

    MouseArea {
        id: selectionArea

        property point pointer: Qt.point(0, 0)
        property point pressPoint: Qt.point(0, 0)
        property bool holdingSelection: false

        function near(x: real, y: real): bool {
            return Math.abs(x - selectionArea.pressPoint.x) + Math.abs(y - selectionArea.pressPoint.y) < DesktopSettings.dragDistance;
        }

        anchors.fill: parent
        anchors.bottomMargin: noticeBar.visible ? noticeBar.height : 0
        acceptedButtons: Qt.LeftButton
        cursorShape: Qt.IBeamCursor
        onPressed: mouse => {
            const tripleClick = tripleClickTimer.running && selectionArea.near(mouse.x, mouse.y);
            tripleClickTimer.stop();
            selectionArea.pointer = Qt.point(mouse.x, mouse.y);
            selectionArea.pressPoint = selectionArea.pointer;
            selectionArea.holdingSelection = tripleClick;
            if (tripleClick) {
                view.selectLineAt(mouse.x, mouse.y);
            } else {
                view.moveCursor(mouse.x, mouse.y, (mouse.modifiers & Qt.ShiftModifier) !== 0 && view.anchorPiece >= 0);
            }
        }
        onPositionChanged: mouse => {
            selectionArea.pointer = Qt.point(mouse.x, mouse.y);
            if (selectionArea.holdingSelection && selectionArea.near(mouse.x, mouse.y)) {
                return;
            }
            selectionArea.holdingSelection = false;
            view.moveCursor(mouse.x, mouse.y, true);
        }
        onDoubleClicked: mouse => {
            if (selectionArea.holdingSelection) {
                return;
            }
            view.selectWordAt(mouse.x, mouse.y);
            selectionArea.holdingSelection = true;
            tripleClickTimer.restart();
        }
    }

    Timer {
        id: tripleClickTimer

        interval: DesktopSettings.doubleClickInterval
    }

    Timer {
        interval: Metrics.selectionScrollInterval
        repeat: true
        running: selectionArea.pressed && (selectionArea.pointer.y < 0 || selectionArea.pointer.y >= selectionArea.height)
        onTriggered: {
            const y = selectionArea.pointer.y;
            scroller.scrollBy(y < 0 ? Math.max(y, -Metrics.selectionScrollMaximumStep) : Math.min(y - selectionArea.height, Metrics.selectionScrollMaximumStep));
            view.moveCursor(selectionArea.pointer.x, y, true);
        }
    }

    ScrollMarker {
        flickable: view.activeFlickable
    }

    Rectangle {
        id: noticeBar

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Metrics.noticeHeight
        color: view.palette.window
        visible: file.truncated

        Text {
            anchors.centerIn: parent
            color: view.palette.windowText
            text: qsTr("Only the first part of this file is shown")
        }
    }

    TextHighlighter {
        document: textEdit.textDocument
        textFile: file.chunked ? null : file
        dark: view.dark
        onApplied: view.showSelection(textEdit, textEdit.selectionRange)
    }
}
