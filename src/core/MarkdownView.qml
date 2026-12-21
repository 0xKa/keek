import QtQuick

PreviewView {
    id: view

    readonly property bool dark: palette.base.hslLightness < 0.5
    property size heldSize: Qt.size(0, 0)
    property int anchorPosition: -1
    property int cursorPosition: 0
    property point revealedAt: Qt.point(0, 0)
    property string hoveredLink
    property string pendingFragment: view.fragment
    readonly property int selectionStart: Math.min(view.anchorPosition, view.cursorPosition)
    readonly property int selectionEnd: Math.max(view.anchorPosition, view.cursorPosition)
    readonly property bool hasSelection: view.anchorPosition >= 0 && view.selectionStart !== view.selectionEnd

    function selectedText(): string {
        return view.hasSelection ? markdown.textBetween(view.selectionStart, view.selectionEnd) : "";
    }

    function select(anchor: int, cursor: int) {
        view.anchorPosition = anchor;
        view.cursorPosition = cursor;
        view.showSelection();
    }

    function clearSelection() {
        view.select(-1, 0);
    }

    function showSelection() {
        if (view.hasSelection) {
            textEdit.select(view.selectionStart, view.selectionEnd);
        } else {
            textEdit.deselect();
        }
    }

    function selectAll() {
        view.select(0, markdown.length);
        markdownSearch.startFrom(0, 0);
    }

    function positionAt(x: real, y: real): int {
        const point = textEdit.mapFromItem(view, x, Math.max(0, Math.min(area.height - 1, y)));
        return textEdit.positionAt(point.x, point.y);
    }

    function moveCursor(x: real, y: real, extend: bool) {
        const position = view.positionAt(x, y);
        view.select(extend && view.anchorPosition >= 0 ? view.anchorPosition : position, position);
        markdownSearch.startFrom(0, view.selectionStart);
    }

    function selectWordAt(x: real, y: real) {
        textEdit.cursorPosition = view.positionAt(x, y);
        textEdit.selectWord();
        view.select(textEdit.selectionStart, textEdit.selectionEnd);
        markdownSearch.startFrom(0, view.selectionStart);
    }

    function selectLineAt(x: real, y: real) {
        const line = markdown.lineAt(view.positionAt(x, y));
        view.select(line.x, line.y);
        markdownSearch.startFrom(0, view.selectionStart);
    }

    function linkAt(x: real, y: real): string {
        const point = textEdit.mapFromItem(view, x, y);
        return textEdit.linkAt(point.x, point.y);
    }

    function scrollToHeading(name: string): bool {
        const position = markdown.headingPosition(name);
        if (position < 0) {
            return false;
        }
        const rect = textEdit.positionToRectangle(position);
        const limit = Math.max(0, area.contentHeight - area.height);
        area.contentY = Math.max(0, Math.min(limit, textEdit.y + rect.y - Metrics.markdownPadding));
        return true;
    }

    function activateLinkAt(x: real, y: real) {
        const href = view.linkAt(x, y);
        if (href === "") {
            return;
        }
        const external = markdown.externalUrl(href);
        if (external.toString() !== "") {
            if (view.controller !== null) {
                view.controller.openUrl(external);
            }
            return;
        }
        const target = markdown.localMarkdownPath(href);
        const targetFragment = markdown.linkFragment(href);
        if (target !== "") {
            if (view.controller !== null && target === view.controller.currentFile) {
                if (targetFragment === "") {
                    area.contentY = 0;
                } else {
                    view.scrollToHeading(targetFragment);
                }
            } else if (view.controller !== null) {
                view.controller.followMarkdownLink(target, targetFragment);
            }
            return;
        }
        if (href.startsWith("#")) {
            view.scrollToHeading(targetFragment);
        }
    }

    function copyText() {
        const selected = view.selectedText();
        const text = selected !== "" ? selected : file.wholeText();
        if (text !== "") {
            view.copyRequested(text, selected === "" ? qsTr("The whole file, as Markdown") : "");
        }
    }

    function nextMatch() {
        markdownSearch.next();
    }

    function previousMatch() {
        markdownSearch.previous();
    }

    function selectMatch() {
        view.select(markdownSearch.currentStart, markdownSearch.currentEnd);
        view.revealMatch();
    }

    function revealMatch() {
        if (markdownSearch.current < 0 || area.height <= 0) {
            return;
        }
        const start = textEdit.mapToItem(view, textEdit.positionToRectangle(markdownSearch.currentStart));
        if (start.y < 0 || start.y + start.height > area.height) {
            keyScroller.scrollBy(start.y - area.height * Metrics.matchRevealFraction);
        }
        if (start.x < 0 || start.x > area.width) {
            keyScroller.scrollByX(start.x - area.width * Metrics.matchRevealFraction);
        }
        view.revealedAt = Qt.point(area.contentX, area.contentY);
    }

    function keepMatchInView() {
        if (markdownSearch.current >= 0 && area.contentX === view.revealedAt.x && area.contentY === view.revealedAt.y) {
            view.revealMatch();
        }
    }

    function applyZoom(level: real, x: real, y: real) {
        const position = view.positionAt(x, y);
        const before = textEdit.mapToItem(view, textEdit.positionToRectangle(position));
        const down = before.height > 0 ? Math.max(0, Math.min(1, (y - before.y) / before.height)) : 0;
        const outside = y - before.y - down * before.height;
        view.chosenZoom = level;
        const after = textEdit.mapToItem(view, textEdit.positionToRectangle(position));
        keyScroller.scrollBy(after.y + down * after.height + outside - y);
    }

    onSearchTextChanged: {
        if (view.searchText === "" && view.searching) {
            view.clearSelection();
        } else if (markdownSearch.query === "") {
            markdownSearch.startFrom(0, view.hasSelection ? view.selectionStart : view.positionAt(0, 0));
        }
        markdownSearch.query = view.searchText;
    }
    onWidthChanged: followTimer.restart()
    onHeightChanged: {
        followTimer.restart();
        if (view.pendingFragment !== "") {
            fragmentTimer.restart();
        }
    }

    searchable: file.ready && markdown.length > 0
    matchCount: markdownSearch.count
    matchIndex: markdownSearch.current
    ready: file.ready
    error: file.error
    copiesText: file.ready
    zoomable: file.ready && markdown.length > 0
    keepsZoom: true
    chosenZoom: view.keptZoom
    zoomStep: Metrics.textZoomStep
    zoomPrecision: Metrics.textZoomPrecision
    minimumZoom: Metrics.textMinimumZoom
    maximumZoom: Metrics.textMaximumZoom
    zoomOrigin: Qt.point(0, 0)
    onZoomedChanged: view.heldSize = Qt.size(view.preferredWidth, view.preferredHeight)
    preferredWidth: view.heldSize.width > 0 ? view.heldSize.width : Metrics.markdownColumns * Metrics.baseFont.averageCharacterWidth + Metrics.markdownPadding * 2
    preferredHeight: view.heldSize.height > 0 ? view.heldSize.height : area.contentHeight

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

    Timer {
        id: fragmentTimer

        interval: 0
        onTriggered: {
            if (view.pendingFragment !== "" && area.height > 0) {
                view.scrollToHeading(view.pendingFragment);
                view.pendingFragment = "";
            }
        }
    }

    KeyScroller {
        id: keyScroller

        flickable: area
        lineStep: metrics.lineSpacing * Metrics.linesPerScrollStep
        columnStep: metrics.averageCharacterWidth * Metrics.horizontalScrollColumns
        pageOverlap: metrics.lineSpacing * Metrics.linesKeptOnPageScroll
    }

    TextFile {
        id: file

        source: view.source
    }

    MarkdownDocument {
        id: markdown

        textFile: file
        document: textEdit.textDocument
        dark: view.dark
        codeColor: Qt.alpha(view.palette.text, Metrics.codeOpacity)
        borderColor: Qt.alpha(view.palette.text, Metrics.borderOpacity)
        linkColor: view.palette.link
        quoteIndent: Metrics.quoteIndent
        codePadding: Metrics.codePadding
        pixelRatio: Screen.devicePixelRatio
        onApplied: {
            view.showSelection();
            decoration.registerPiece(0, textEdit, textEdit.textDocument, 1);
            matchHighlights.registerPiece(0, textEdit, textEdit.textDocument, 1);
            if (view.pendingFragment !== "") {
                fragmentTimer.restart();
            }
        }
    }

    MarkdownSearch {
        id: markdownSearch

        content: markdown
        matchCase: view.searchMatchCase
        onMatchChosen: view.selectMatch()
        onMatchLost: view.clearSelection()
    }

    FontMetrics {
        id: metrics

        font: textEdit.font
    }

    Rectangle {
        anchors.fill: parent
        color: view.palette.base
    }

    MarkdownDecoration {
        id: decoration

        objectName: "markdownDecoration"
        anchors.fill: parent
        codeColor: markdown.codeColor
        barColor: markdown.borderColor
        cornerRadius: Metrics.cornerRadius
        codePadding: Metrics.codePadding
        quoteIndent: Metrics.quoteIndent
        barWidth: Metrics.quoteBarWidth
        scrollX: area.contentX
        scrollY: area.contentY
    }

    MatchHighlights {
        id: matchHighlights

        objectName: "matchHighlights"
        anchors.fill: parent
        search: markdownSearch
        color: Qt.alpha(DesktopSettings.matchColor, Metrics.matchOpacity)
        cornerRadius: Metrics.matchRadius
        scrollX: area.contentX
        scrollY: area.contentY
    }

    Flickable {
        id: area

        objectName: "markdownFlickable"
        anchors.fill: parent
        contentWidth: Math.max(width, textEdit.x + textEdit.contentWidth + Metrics.markdownPadding)
        contentHeight: textEdit.height + Metrics.markdownPadding * 2
        flickableDirection: Flickable.AutoFlickIfNeeded
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        TextEdit {
            id: textEdit

            objectName: "markdownText"
            x: Metrics.markdownPadding
            y: Metrics.markdownPadding
            width: area.width - Metrics.markdownPadding * 2
            font.pointSize: Metrics.baseFontSize * view.zoomLevel
            color: view.palette.text
            selectionColor: view.palette.highlight
            selectedTextColor: view.palette.highlightedText
            textFormat: TextEdit.RichText
            wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
            readOnly: true
            selectByMouse: false
            activeFocusOnPress: false
            persistentSelection: true
        }
    }

    SelectionArea {
        objectName: "markdownSelection"
        anchors.fill: parent
        scroller: keyScroller
        horizontalScroll: area.contentWidth > area.width
        pointing: view.hoveredLink !== ""
        onSelectionStarted: (x, y, extend) => view.moveCursor(x, y, extend)
        onSelectionMoved: (x, y) => view.moveCursor(x, y, true)
        onWordRequested: (x, y) => view.selectWordAt(x, y)
        onLineRequested: (x, y) => view.selectLineAt(x, y)
        onPointerMoved: (x, y) => {
            const href = view.linkAt(x, y);
            view.hoveredLink = markdown.isActionableLink(href) ? href : "";
        }
        onPointerExited: view.hoveredLink = ""
        onPointerClicked: (x, y) => view.activateLinkAt(x, y)
    }

    ScrollMarker {
        objectName: "verticalScrollMarker"
        scroller: keyScroller
    }

    ScrollMarker {
        objectName: "horizontalScrollMarker"
        scroller: keyScroller
        orientation: Qt.Horizontal
    }
}
