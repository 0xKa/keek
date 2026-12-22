pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Pdf

PreviewView {
    id: view

    property bool firstPageShown: false
    property int loadingPages: 0
    readonly property real pageWidth: Math.max(0, list.width - Metrics.margin * 2)
    readonly property size firstPage: pdfDocument.status === PdfDocument.Ready && pdfDocument.pageCount > 0 ? pdfDocument.pagePointSize(0) : Qt.size(0, 0)
    readonly property real preferredZoom: firstPage.width <= 0 || firstPage.height <= 0 ? 0 : Math.min(Metrics.pdfFullScale, (view.available.width - Metrics.margin * 2) / firstPage.width, (view.available.height - Metrics.pageSpacing * 2) / firstPage.height)
    readonly property bool scrollsSideways: list.contentWidth > list.width
    readonly property real targetPageWidth: Math.max(view.pageWidth, view.preferredWidth - Metrics.margin * 2)
    property int anchorPage: -1
    property int anchorIndex: 0
    property int cursorPage: -1
    property int cursorIndex: 0
    property point revealedAt: Qt.point(0, 0)
    property bool pointerInside: false
    property point pointerPosition: Qt.point(0, 0)
    property bool pointerControl: false
    readonly property bool linkModifier: view.controlHeld || view.pointerControl
    property int hoveredLinkPage: -1
    property list<rect> hoveredLinkBoxes: []
    readonly property bool anchorFirst: view.anchorPage < view.cursorPage || (view.anchorPage === view.cursorPage && view.anchorIndex <= view.cursorIndex)
    readonly property int startPage: view.anchorFirst ? view.anchorPage : view.cursorPage
    readonly property int startIndex: view.anchorFirst ? view.anchorIndex : view.cursorIndex
    readonly property int endPage: view.anchorFirst ? view.cursorPage : view.anchorPage
    readonly property int endIndex: view.anchorFirst ? view.cursorIndex : view.anchorIndex
    readonly property bool hasSelection: view.anchorPage >= 0 && (view.startPage !== view.endPage || view.startIndex !== view.endIndex)

    function selectedText(): string {
        if (!view.hasSelection) {
            return "";
        }
        const parts = [];
        for (let page = view.startPage; page <= view.endPage; ++page) {
            const range = view.selectionIn(page);
            parts.push(pdfText.text(page, range.x, range.y));
        }
        return parts.join("\n");
    }

    function selectionIn(page: int): point {
        if (!view.hasSelection || page < view.startPage || page > view.endPage) {
            return Qt.point(0, 0);
        }
        return Qt.point(page === view.startPage ? view.startIndex : 0, page === view.endPage ? view.endIndex : -1);
    }

    function highlightsIn(page: int): list<rect> {
        const range = view.selectionIn(page);
        if (range.y >= 0 && range.y <= range.x) {
            return [];
        }
        return pdfText.bounds(page, range.x, range.y);
    }

    function selectAll() {
        const last = pdfText.pageCount() - 1;
        if (last < 0) {
            return;
        }
        view.anchorPage = 0;
        view.anchorIndex = 0;
        view.cursorPage = last;
        view.cursorIndex = pdfText.length(last);
        pdfSearch.startFrom(0, 0);
    }

    function pageAt(y: real): int {
        const contentY = list.contentY + y;
        for (const offset of [0, -Metrics.pageSpacing, Metrics.pageSpacing]) {
            const page = list.itemAt(list.width / 2, contentY + offset) as PdfPage;
            if (page !== null) {
                return page.index;
            }
        }
        return y < list.height / 2 ? 0 : list.count - 1;
    }

    function moveCursor(x: real, y: real, extend: bool): bool {
        const inside = Math.max(0, Math.min(list.height - 1, y));
        const index = view.pageAt(inside);
        const page = list.itemAtIndex(index) as PdfPage;
        if (page === null || page.zoom <= 0) {
            return false;
        }
        const point = page.paper.mapFromItem(view, x, inside);
        view.cursorPage = index;
        view.cursorIndex = pdfText.indexAt(index, Qt.point(point.x / page.zoom, point.y / page.zoom));
        if (!extend) {
            view.anchorPage = view.cursorPage;
            view.anchorIndex = view.cursorIndex;
        }
        pdfSearch.startFrom(view.startPage, view.startIndex);
        return true;
    }

    function clearSelection() {
        view.anchorPage = -1;
        view.cursorPage = -1;
    }

    function nextMatch() {
        pdfSearch.next();
    }

    function previousMatch() {
        pdfSearch.previous();
    }

    function startSearchHere() {
        if (view.hasSelection) {
            pdfSearch.startFrom(view.startPage, view.startIndex);
            return;
        }
        const index = view.pageAt(0);
        const page = list.itemAtIndex(index) as PdfPage;
        const top = page !== null && page.zoom > 0 ? page.paper.mapFromItem(view, 0, 0).y / page.zoom : 0;
        pdfSearch.startFrom(Math.max(0, index), top > 0 ? pdfText.indexAt(index, Qt.point(0, top)) : 0);
    }

    function selectMatch() {
        view.anchorPage = pdfSearch.currentPiece;
        view.anchorIndex = pdfSearch.currentStart;
        view.cursorPage = pdfSearch.currentPiece;
        view.cursorIndex = pdfSearch.currentEnd;
        view.revealMatch();
    }

    function revealMatch() {
        const index = pdfSearch.currentPiece;
        if (index < 0 || !view.firstPageShown || list.height <= 0) {
            return;
        }
        const boxes = pdfText.bounds(index, pdfSearch.currentStart, pdfSearch.currentEnd);
        if (boxes.length === 0) {
            return;
        }
        if (list.itemAtIndex(index) === null) {
            list.positionViewAtIndex(index, ListView.Beginning);
            list.forceLayout();
        }
        const page = list.itemAtIndex(index) as PdfPage;
        if (page === null) {
            return;
        }
        const box = page.paper.mapToItem(view, Qt.rect(boxes[0].x * page.zoom, boxes[0].y * page.zoom, boxes[0].width * page.zoom, boxes[0].height * page.zoom));
        if (box.y < 0 || box.y + box.height > list.height) {
            keyScroller.scrollBy(box.y - list.height * Metrics.matchRevealFraction);
        }
        if (view.scrollsSideways && (box.x < 0 || box.x + box.width > list.width)) {
            keyScroller.scrollByX(box.x - list.width * Metrics.matchRevealFraction);
        }
        view.revealedAt = Qt.point(list.contentX, list.contentY);
    }

    function keepMatchInView() {
        if (pdfSearch.current >= 0 && list.contentX === view.revealedAt.x && list.contentY === view.revealedAt.y) {
            view.revealMatch();
        }
    }

    function applyZoom(level: real, x: real, y: real) {
        const index = view.pageAt(y);
        const page = list.itemAtIndex(index) as PdfPage;
        if (page === null || page.paper.width <= 0 || page.height <= 0) {
            view.chosenZoom = level;
            return;
        }
        const point = page.paper.mapFromItem(view, x, y);
        const across = Math.max(0, Math.min(1, point.x / page.paper.width));
        const inside = Math.max(0, Math.min(page.height, point.y));
        const down = inside / page.height;
        const outside = point.y - inside;
        view.chosenZoom = level;
        list.forceLayout();
        list.positionViewAtIndex(index, ListView.Beginning);
        const zoomed = list.itemAtIndex(index) as PdfPage;
        if (zoomed === null) {
            return;
        }
        const target = zoomed.paper.mapToItem(view, across * zoomed.paper.width, down * zoomed.height + outside);
        keyScroller.scrollBy(target.y - y);
        keyScroller.scrollByX(target.x - x);
    }

    function selectWordAt(x: real, y: real) {
        if (!view.moveCursor(x, y, false)) {
            return;
        }
        const word = pdfText.wordAt(view.cursorPage, view.cursorIndex);
        view.anchorIndex = word.x;
        view.cursorIndex = word.y;
    }

    function selectLineAt(x: real, y: real) {
        if (!view.moveCursor(x, y, false)) {
            return;
        }
        const line = pdfText.lineAt(view.cursorPage, view.cursorIndex);
        view.anchorIndex = line.x;
        view.cursorIndex = line.y;
    }

    function pageUnder(x: real, y: real): PdfPage {
        const page = list.itemAt(list.contentX + x, list.contentY + y) as PdfPage;
        if (page === null || page.zoom <= 0) {
            return null;
        }
        const point = page.paper.mapFromItem(view, x, y);
        if (point.x < 0 || point.y < 0 || point.x > page.paper.width || point.y > page.paper.height) {
            return null;
        }
        return page;
    }

    function pointOnPage(page: PdfPage, x: real, y: real): point {
        const mapped = page.paper.mapFromItem(view, x, y);
        return Qt.point(mapped.x / page.zoom, mapped.y / page.zoom);
    }

    function clearHoverLink() {
        view.hoveredLinkPage = -1;
        view.hoveredLinkBoxes = [];
    }

    function refreshHoverLink() {
        if (!view.pointerInside || !view.linkModifier) {
            view.clearHoverLink();
            return;
        }
        const page = view.pageUnder(view.pointerPosition.x, view.pointerPosition.y);
        if (page === null) {
            view.clearHoverLink();
            return;
        }
        const boxes = pdfText.linkBoundsAt(page.index, view.pointOnPage(page, view.pointerPosition.x, view.pointerPosition.y));
        view.hoveredLinkPage = boxes.length > 0 ? page.index : -1;
        view.hoveredLinkBoxes = boxes;
    }

    function jumpToPage(targetPage: int, location: point) {
        if (targetPage < 0 || targetPage >= list.count) {
            return;
        }
        list.positionViewAtIndex(targetPage, ListView.Beginning);
        list.forceLayout();
        const page = list.itemAtIndex(targetPage) as PdfPage;
        if (page !== null && location.y > 0) {
            const top = page.paper.mapToItem(view, 0, location.y * page.zoom).y;
            keyScroller.scrollBy(top);
        }
    }

    function activateLinkAt(x: real, y: real) {
        const page = view.pageUnder(x, y);
        if (page === null) {
            return;
        }
        const pt = view.pointOnPage(page, x, y);
        const url = pdfText.linkUrlAt(page.index, pt);
        if (url.toString() !== "") {
            if (view.controller !== null) {
                view.controller.openUrl(url);
            }
            return;
        }
        const targetPage = pdfText.linkPageAt(page.index, pt);
        if (targetPage >= 0) {
            view.jumpToPage(targetPage, pdfText.linkLocationAt(page.index, pt));
        }
    }

    onSearchTextChanged: {
        if (view.searchText === "" && view.searching) {
            view.clearSelection();
        } else if (pdfSearch.query === "") {
            view.startSearchHere();
        }
        pdfSearch.query = view.searchText;
    }
    onWidthChanged: followTimer.restart()
    onHeightChanged: followTimer.restart()
    onFirstPageShownChanged: revealTimer.restart()
    onLinkModifierChanged: view.refreshHoverLink()

    searchable: pdfDocument.status === PdfDocument.Ready && pdfDocument.pageCount > 0
    matchCount: pdfSearch.count
    matchIndex: pdfSearch.current
    searchRunning: pdfSearch.running
    presentable: pdfDocument.status === PdfDocument.Ready && (pdfDocument.pageCount === 0 || view.firstPageShown)
    ready: view.presentable && view.loadingPages === 0 && !view.zoomSettling
    zoomable: view.firstPageShown && view.pageWidth > 0
    automaticZoom: view.firstPage.width > 0 ? Math.min(view.pageWidth / view.firstPage.width / Metrics.pdfFullScale, 1) : 1
    minimumZoom: Math.min(view.automaticZoom, Metrics.pdfMinimumZoom)
    maximumZoom: Metrics.pdfMaximumZoom
    zoomOrigin: Qt.point(view.width / 2, 0)
    password: view.controller !== null ? view.controller.keptPassword(view.source) : ""
    error: view.locked ? (view.password !== "" ? qsTr("That password did not work. Try again.") : qsTr("This PDF is protected by a password.")) : pdfDocument.status === PdfDocument.Error ? qsTr("This PDF could not be opened. It may be damaged.") : ""
    preferredWidth: view.preferredZoom > 0 ? Math.round(view.firstPage.width * view.preferredZoom) + Metrics.margin * 2 : 0
    preferredHeight: view.preferredZoom > 0 ? Math.round(view.firstPage.height * view.preferredZoom) + Metrics.pageSpacing * 2 : 0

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
        id: revealTimer

        interval: 0
        onTriggered: view.revealMatch()
    }

    KeyScroller {
        id: keyScroller

        flickable: list
        lineStep: Metrics.panStep
        columnStep: Metrics.panStep
        pageOverlap: Metrics.panStep
    }

    PdfDocument {
        id: pdfDocument

        password: view.password
        source: view.source
        onSourceChanged: {
            view.firstPageShown = false;
            view.locked = false;
        }
        onPasswordRequired: view.locked = true
        onStatusChanged: {
            if (pdfDocument.status !== PdfDocument.Ready) {
                return;
            }
            view.locked = false;
            if (view.password !== "" && view.controller !== null) {
                view.controller.keepPassword(view.source, view.password);
            }
        }
    }

    PdfText {
        id: pdfText

        password: view.password
        source: view.locked ? "" : view.source
    }

    PdfSearch {
        id: pdfSearch

        password: view.password
        source: view.locked ? "" : view.source
        matchCase: view.searchMatchCase
        onMatchChosen: view.selectMatch()
        onMatchLost: view.clearSelection()
    }

    ListView {
        id: list

        anchors.fill: parent
        topMargin: Metrics.pageSpacing
        bottomMargin: Metrics.pageSpacing
        spacing: Metrics.pageSpacing
        contentWidth: view.chosenZoom > 0 ? Math.max(width, Math.round(pdfDocument.maxPageWidth * view.chosenZoom * Metrics.pdfFullScale) + Metrics.margin * 2) : width
        flickableDirection: Flickable.AutoFlickIfNeeded
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        model: pdfDocument.status === PdfDocument.Ready ? pdfDocument.pageCount : 0

        delegate: PdfPage {
            id: page

            width: list.contentWidth
            document: pdfDocument
            pageWidth: view.pageWidth
            targetPageWidth: view.targetPageWidth
            chosenZoom: view.chosenZoom
            settledZoom: view.settledZoom
            highlights: view.highlightsIn(page.index)
            linkBoxes: page.index === view.hoveredLinkPage ? view.hoveredLinkBoxes : []
            search: pdfSearch
            onLoadingChanged: view.loadingPages += page.loading ? 1 : -1
            Component.onDestruction: {
                if (page.loading) {
                    view.loadingPages -= 1;
                }
            }
            onImageReady: {
                if (page.index === 0) {
                    view.firstPageShown = true;
                }
            }
        }
    }

    SelectionArea {
        objectName: "pdfSelection"
        anchors.fill: parent
        scroller: keyScroller
        horizontalScroll: view.scrollsSideways
        pointing: view.hoveredLinkBoxes.length > 0
        onSelectionStarted: (x, y, extend) => view.moveCursor(x, y, extend && view.anchorPage >= 0)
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
            view.clearHoverLink();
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
    }
}
