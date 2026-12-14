pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Pdf

PreviewView {
    id: view

    property bool firstPageShown: false
    property bool locked: false
    readonly property real pageWidth: Math.max(0, list.width - Metrics.margin * 2)
    readonly property size firstPage: pdfDocument.status === PdfDocument.Ready && pdfDocument.pageCount > 0 ? pdfDocument.pagePointSize(0) : Qt.size(0, 0)
    readonly property real preferredZoom: firstPage.width <= 0 || firstPage.height <= 0 ? 0 : Math.min(Metrics.pdfMaximumZoom, (view.available.width - Metrics.margin * 2) / firstPage.width, (view.available.height - Metrics.pageSpacing * 2) / firstPage.height)
    readonly property real targetPageWidth: Math.max(view.pageWidth, view.preferredWidth - Metrics.margin * 2)
    property int anchorPage: -1
    property int anchorIndex: 0
    property int cursorPage: -1
    property int cursorIndex: 0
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
        return true;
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

    ready: pdfDocument.status === PdfDocument.Ready && (pdfDocument.pageCount === 0 || view.firstPageShown)
    error: view.locked ? qsTr("This PDF is protected by a password.") : pdfDocument.status === PdfDocument.Error ? qsTr("This PDF could not be opened. It may be damaged.") : ""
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

    KeyScroller {
        id: keyScroller

        flickable: list
        lineStep: Metrics.pdfLineStep
        pageOverlap: Metrics.pdfLineStep
    }

    PdfDocument {
        id: pdfDocument

        source: view.source
        onSourceChanged: {
            view.firstPageShown = false;
            view.locked = false;
        }
        onPasswordRequired: view.locked = true
    }

    PdfText {
        id: pdfText

        source: view.locked ? "" : view.source
    }

    ListView {
        id: list

        anchors.fill: parent
        topMargin: Metrics.pageSpacing
        bottomMargin: Metrics.pageSpacing
        spacing: Metrics.pageSpacing
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        model: pdfDocument.status === PdfDocument.Ready ? pdfDocument.pageCount : 0

        delegate: PdfPage {
            id: page

            width: list.width
            document: pdfDocument
            pageWidth: view.pageWidth
            targetPageWidth: view.targetPageWidth
            highlights: view.highlightsIn(page.index)
            onImageReady: {
                if (page.index === 0) {
                    view.firstPageShown = true;
                }
            }
        }
    }

    SelectionArea {
        anchors.fill: parent
        scroller: keyScroller
        onSelectionStarted: (x, y, extend) => view.moveCursor(x, y, extend && view.anchorPage >= 0)
        onSelectionMoved: (x, y) => view.moveCursor(x, y, true)
        onWordRequested: (x, y) => view.selectWordAt(x, y)
        onLineRequested: (x, y) => view.selectLineAt(x, y)
    }

    ScrollMarker {
        flickable: list
    }
}
