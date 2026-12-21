pragma ComponentBehavior: Bound

import QtQuick

PreviewView {
    id: view

    readonly property bool dark: palette.base.hslLightness < 0.5
    readonly property Flickable activeFlickable: file.chunked ? chunkList : flickable
    readonly property bool showLineNumbers: TextSettings.lineNumbers === TextSettings.LineNumbers.All || (TextSettings.lineNumbers === TextSettings.LineNumbers.CodeOnly && file.codeFile)
    readonly property bool wrapLines: TextSettings.wrapLines || file.hasRightToLeft
    readonly property int lineNumberDigits: Math.max(1, String(file.lineCount).length)
    readonly property real lineNumberWidth: view.showLineNumbers ? Math.ceil(lineNumberMetrics.advanceWidth) : 0
    readonly property real gutterExtraWidth: view.showLineNumbers ? view.lineNumberWidth + Metrics.lineNumberSpacing : 0
    readonly property real textLeft: Metrics.textPaddingX + view.gutterExtraWidth
    readonly property real textViewportLeft: view.showLineNumbers ? view.textLeft : 0
    readonly property real unwrappedContentWidth: view.textLeft + file.maxLineWidth + Metrics.margin
    property size heldSize: Qt.size(0, 0)
    property int anchorPiece: -1
    property int anchorPosition: 0
    property int cursorPiece: -1
    property int cursorPosition: 0
    property bool selectedAll: false
    property point revealedAt: Qt.point(0, 0)
    property bool pointerInside: false
    property point pointerPosition: Qt.point(0, 0)
    property bool pointerControl: false
    readonly property bool linkModifier: view.controlHeld || view.pointerControl
    readonly property bool anchorFirst: view.anchorPiece < view.cursorPiece || (view.anchorPiece === view.cursorPiece && view.anchorPosition <= view.cursorPosition)
    readonly property int startPiece: view.anchorFirst ? view.anchorPiece : view.cursorPiece
    readonly property int startPosition: view.anchorFirst ? view.anchorPosition : view.cursorPosition
    readonly property int endPiece: view.anchorFirst ? view.cursorPiece : view.anchorPiece
    readonly property int endPosition: view.anchorFirst ? view.cursorPosition : view.anchorPosition
    readonly property bool hasSelection: view.anchorPiece >= 0 && (view.startPiece !== view.endPiece || view.startPosition !== view.endPosition)

    function syncMainPiece() {
        if (file.ready && !file.chunked) {
            numberGutter.registerPiece(0, textEdit, textEdit.textDocument, 1);
            matchHighlights.registerPiece(0, textEdit, textEdit.textDocument, 1);
            links.registerPiece(0, textEdit, textEdit.textDocument, 1);
        } else {
            numberGutter.unregisterPiece(0, textEdit);
            matchHighlights.unregisterPiece(0, textEdit);
            links.unregisterPiece(0, textEdit);
        }
    }

    function refreshHoverLink() {
        if (!view.pointerInside) {
            links.clearHover();
            return;
        }
        links.updateHover(view.pointerPosition.x, view.pointerPosition.y, view.linkModifier);
    }

    function activateLinkAt(x: real, y: real) {
        const url = links.urlAt(x, y);
        if (url.toString() !== "" && view.controller !== null) {
            view.controller.openUrl(url);
        }
    }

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
        view.selectedAll = true;
        textSearch.startFrom(0, 0);
    }

    function pieceAt(y: real): int {
        if (!file.chunked) {
            return 0;
        }
        const chunk = chunkList.itemAt(chunkList.contentX + chunkList.width / 2, chunkList.contentY + y) as TextChunk;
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
        const insideY = Math.max(0, Math.min(view.activeFlickable.height - 1, y));
        const insideX = view.wrapLines ? x : Math.max(view.textViewportLeft, Math.min(view.width - 1, x));
        const piece = view.pieceAt(insideY);
        const edit = view.editFor(piece);
        if (edit === null) {
            return false;
        }
        view.selectedAll = false;
        const point = edit.mapFromItem(view, insideX, insideY);
        view.cursorPiece = piece;
        view.cursorPosition = edit.positionAt(point.x, point.y);
        if (!extend) {
            view.anchorPiece = view.cursorPiece;
            view.anchorPosition = view.cursorPosition;
        }
        textSearch.startFrom(view.startPiece, view.startPosition);
        return true;
    }

    function applyZoom(level: real, x: real, y: real) {
        const piece = view.pieceAt(y);
        const edit = view.editFor(piece);
        if (edit === null) {
            view.chosenZoom = level;
            return;
        }
        const point = edit.mapFromItem(view, x, y);
        const position = edit.positionAt(point.x, point.y);
        const before = edit.positionToRectangle(position);
        const inside = Math.max(0, Math.min(before.height, point.y - before.y));
        const down = inside / before.height;
        const outside = point.y - before.y - inside;
        const columns = (view.activeFlickable.contentX + Math.max(0, x - view.textLeft)) / metrics.averageCharacterWidth;
        view.chosenZoom = level;
        if (file.chunked) {
            chunkList.forceLayout();
            chunkList.positionViewAtIndex(piece, ListView.Beginning);
        }
        const zoomed = view.editFor(piece);
        if (zoomed === null) {
            return;
        }
        const after = zoomed.positionToRectangle(position);
        keyScroller.scrollBy(zoomed.mapToItem(view, 0, after.y + down * after.height + outside).y - y);
        if (!view.wrapLines) {
            keyScroller.scrollByX(columns * metrics.averageCharacterWidth - Math.max(0, x - view.textLeft) - view.activeFlickable.contentX);
        }
    }

    function clearSelection() {
        view.anchorPiece = -1;
        view.cursorPiece = -1;
        view.selectedAll = false;
    }

    function nextMatch() {
        textSearch.next();
    }

    function previousMatch() {
        textSearch.previous();
    }

    function startSearchHere() {
        if (view.hasSelection) {
            textSearch.startFrom(view.startPiece, view.startPosition);
            return;
        }
        const piece = view.pieceAt(0);
        const edit = view.editFor(piece);
        if (edit !== null) {
            textSearch.startFrom(piece, edit.positionAt(0, edit.mapFromItem(view, 0, 0).y));
        }
    }

    function selectMatch() {
        view.anchorPiece = textSearch.currentPiece;
        view.anchorPosition = textSearch.currentStart;
        view.cursorPiece = textSearch.currentPiece;
        view.cursorPosition = textSearch.currentEnd;
        view.selectedAll = false;
        view.revealMatch();
    }

    function revealMatch() {
        const piece = textSearch.currentPiece;
        const area = view.activeFlickable;
        if (piece < 0 || area.height <= 0) {
            return;
        }
        if (view.editFor(piece) === null) {
            chunkList.positionViewAtIndex(piece, ListView.Beginning);
            chunkList.forceLayout();
        }
        const edit = view.editFor(piece);
        if (edit === null) {
            return;
        }
        const start = edit.mapToItem(view, edit.positionToRectangle(textSearch.currentStart));
        if (start.y < 0 || start.y + start.height > area.height) {
            keyScroller.scrollBy(start.y - area.height * Metrics.matchRevealFraction);
        }
        if (!view.wrapLines) {
            const end = edit.mapToItem(view, edit.positionToRectangle(textSearch.currentEnd));
            const left = view.textLeft;
            const right = view.width - Metrics.margin;
            if (start.x < left) {
                keyScroller.scrollByX(start.x - left - (right - left) * Metrics.matchRevealFraction);
            } else if (end.x > right) {
                keyScroller.scrollByX(Math.min(start.x - left, end.x - right + (right - left) * Metrics.matchRevealFraction));
            }
        }
        view.revealedAt = Qt.point(area.contentX, area.contentY);
    }

    function keepMatchInView() {
        const area = view.activeFlickable;
        if (textSearch.current >= 0 && area.contentX === view.revealedAt.x && area.contentY === view.revealedAt.y) {
            view.revealMatch();
        }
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

    function copyText() {
        const selected = view.selectedText();
        const text = selected !== "" ? selected : file.wholeText();
        if (text !== "") {
            view.copyRequested(text, selected === "" && file.tooLargeToCopy ? qsTr("Only the first %1 MiB").arg(file.copyLimitMebibytes) : "");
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

    Component.onCompleted: view.syncMainPiece()
    onWrapLinesChanged: {
        flickable.contentX = 0;
        chunkList.contentX = 0;
        numberGutter.invalidate();
        links.clearHover();
    }
    onLinkModifierChanged: view.refreshHoverLink()

    onSearchTextChanged: {
        if (view.searchText === "" && view.searching) {
            view.clearSelection();
        } else if (textSearch.query === "") {
            view.startSearchHere();
        }
        textSearch.query = view.searchText;
    }
    onWidthChanged: followTimer.restart()
    onHeightChanged: followTimer.restart()

    searchable: file.ready && file.pieceCount > 0
    matchCount: textSearch.count
    matchIndex: textSearch.current
    ready: file.ready
    error: file.error
    copiesText: file.ready
    zoomable: file.ready && file.pieceCount > 0
    keepsZoom: true
    chosenZoom: view.keptZoom
    zoomStep: Metrics.textZoomStep
    zoomPrecision: Metrics.textZoomPrecision
    minimumZoom: Metrics.textMinimumZoom
    maximumZoom: Metrics.textMaximumZoom
    zoomOrigin: Qt.point(0, 0)
    onZoomedChanged: view.heldSize = Qt.size(view.preferredWidth, view.preferredHeight)
    preferredWidth: view.heldSize.width > 0 ? view.heldSize.width : Math.min(file.columns, Metrics.textColumns) * metrics.averageCharacterWidth + view.textLeft + Metrics.margin
    preferredHeight: view.heldSize.height > 0 ? view.heldSize.height : (file.chunked ? file.lineCount * metrics.lineSpacing + Metrics.textPaddingY * 2 : flickable.contentHeight) + (noticeBar.visible ? noticeBar.height : 0)

    Keys.onPressed: event => {
        if (event.matches(StandardKey.SelectAll)) {
            view.selectAll();
            event.accepted = true;
            return;
        }
        event.accepted = keyScroller.handle(event);
    }

    Timer {
        id: followTimer

        interval: 0
        onTriggered: view.keepMatchInView()
    }

    KeyScroller {
        id: keyScroller

        flickable: view.activeFlickable
        lineStep: metrics.lineSpacing * Metrics.linesPerScrollStep
        columnStep: metrics.averageCharacterWidth * Metrics.horizontalScrollColumns
        pageOverlap: metrics.lineSpacing * Metrics.linesKeptOnPageScroll
    }

    TextFile {
        id: file

        source: view.source
        tabWidth: Metrics.tabWidthInCharacters
        fontScale: view.zoomLevel
        onContentChanged: {
            flickable.contentX = 0;
            chunkList.contentX = 0;
            view.syncMainPiece();
        }
    }

    TextSearch {
        id: textSearch

        textFile: file
        matchCase: view.searchMatchCase
        onMatchChosen: view.selectMatch()
        onMatchLost: view.clearSelection()
    }

    FontMetrics {
        id: metrics

        font: file.font
    }

    TextMetrics {
        id: lineNumberMetrics

        font: file.font
        text: "0".repeat(view.lineNumberDigits)
    }

    Rectangle {
        anchors.fill: parent
        color: view.palette.base
    }

    MatchHighlights {
        id: matchHighlights

        objectName: "matchHighlights"
        width: parent.width
        height: view.activeFlickable.height
        search: textSearch
        color: Qt.alpha(DesktopSettings.matchColor, Metrics.matchOpacity)
        cornerRadius: Metrics.matchRadius
        scrollX: view.activeFlickable.contentX
        scrollY: view.activeFlickable.contentY
    }

    Flickable {
        id: flickable

        objectName: "textFlickable"
        anchors.fill: parent
        anchors.bottomMargin: noticeBar.visible ? noticeBar.height : 0
        contentWidth: view.wrapLines ? width : Math.max(width, view.unwrappedContentWidth)
        contentHeight: textEdit.height + Metrics.textPaddingY * 2
        flickableDirection: view.wrapLines ? Flickable.VerticalFlick : Flickable.AutoFlickIfNeeded
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        visible: !file.chunked

        TextEdit {
            id: textEdit

            objectName: "textEdit"
            readonly property point selectionRange: view.selectionIn(0)

            x: view.textLeft
            y: Metrics.textPaddingY
            width: Math.ceil(flickable.contentWidth - view.textLeft - Metrics.margin)
            font: file.font
            color: view.palette.text
            selectionColor: view.palette.highlight
            selectedTextColor: view.palette.highlightedText
            textFormat: TextEdit.PlainText
            wrapMode: view.wrapLines ? TextEdit.WrapAtWordBoundaryOrAnywhere : TextEdit.NoWrap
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

        objectName: "textChunkList"
        anchors.fill: parent
        anchors.bottomMargin: noticeBar.visible ? noticeBar.height : 0
        topMargin: Metrics.textPaddingY
        bottomMargin: Metrics.textPaddingY
        contentWidth: view.wrapLines ? width : Math.max(width, view.unwrappedContentWidth)
        flickableDirection: view.wrapLines ? Flickable.VerticalFlick : Flickable.AutoFlickIfNeeded
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        visible: file.chunked
        model: file.chunked ? file.chunkCount : 0

        delegate: TextChunk {
            id: chunk

            readonly property point selectionRange: view.selectionIn(chunk.index)

            width: chunkList.contentWidth
            textFile: file
            gutter: numberGutter
            highlights: matchHighlights
            linkOverlay: links
            dark: view.dark
            wrapLines: view.wrapLines
            tabStopDistance: metrics.averageCharacterWidth * Metrics.tabWidthInCharacters
            textLeft: view.textLeft
            onSelectionRangeChanged: view.showSelection(chunk.edit, chunk.selectionRange)
            onTextReplaced: view.showSelection(chunk.edit, chunk.selectionRange)
        }
    }

    TextLinkOverlay {
        id: links

        objectName: "textLinkOverlay"
        width: parent.width
        height: view.activeFlickable.height
        color: view.palette.link
        leftEdge: view.textViewportLeft
        scrollX: view.activeFlickable.contentX
        scrollY: view.activeFlickable.contentY
    }

    Rectangle {
        x: 0
        y: 0
        width: view.textLeft
        height: view.activeFlickable.height
        color: view.palette.base
        visible: view.showLineNumbers
    }

    LineNumberGutter {
        id: numberGutter

        objectName: "lineNumberGutter"
        x: 0
        y: 0
        width: Metrics.textPaddingX + view.lineNumberWidth
        height: view.activeFlickable.height
        visible: view.showLineNumbers
        font: file.font
        textColor: view.palette.text
        highlightColor: view.palette.highlight
        numberOpacity: Metrics.lineNumberOpacity
        arrowOpacity: Metrics.wrapArrowOpacity
        totalLineCount: file.lineCount
        startPiece: view.startPiece
        startPosition: view.startPosition
        endPiece: view.endPiece
        endPosition: view.endPosition
        hasSelection: view.hasSelection
        allSelected: view.selectedAll
        scrollY: view.activeFlickable.contentY
    }

    SelectionArea {
        objectName: "textSelection"
        anchors.fill: parent
        anchors.bottomMargin: noticeBar.visible ? noticeBar.height : 0
        scroller: keyScroller
        horizontalScroll: !view.wrapLines && view.activeFlickable.contentWidth > view.activeFlickable.width
        leftScrollEdge: view.textViewportLeft
        pointing: links.active
        onSelectionStarted: (x, y, extend) => view.moveCursor(x, y, extend && view.anchorPiece >= 0)
        onSelectionMoved: (x, y) => view.moveCursor(x, y, true)
        onWordRequested: (x, y) => view.selectWordAt(x, y)
        onLineRequested: (x, y) => view.selectLineAt(x, y)
        onPointerMoved: (x, y, modifiers) => {
            view.pointerInside = true;
            view.pointerPosition = Qt.point(x, y);
            view.pointerControl = (modifiers & Qt.ControlModifier) !== 0;
            view.refreshHoverLink();
        }
        onPointerExited: {
            view.pointerInside = false;
            view.pointerControl = false;
            links.clearHover();
        }
        onPointerClicked: (x, y, modifiers) => {
            if ((modifiers & Qt.ControlModifier) !== 0 || view.controlHeld) {
                view.activateLinkAt(x, y);
            }
        }
    }

    ScrollMarker {
        objectName: "verticalScrollMarker"
        scroller: keyScroller
    }

    ScrollMarker {
        objectName: "horizontalScrollMarker"
        scroller: keyScroller
        orientation: Qt.Horizontal
        startInset: view.textViewportLeft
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
            text: view.searchText !== "" ? qsTr("Only the first part of this file is shown and searched") : qsTr("Only the first part of this file is shown")
        }
    }

    TextHighlighter {
        document: textEdit.textDocument
        textFile: file.chunked ? null : file
        dark: view.dark
        onApplied: {
            view.showSelection(textEdit, textEdit.selectionRange);
            numberGutter.invalidate();
            matchHighlights.invalidate();
            links.invalidate();
        }
    }
}
