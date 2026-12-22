pragma ComponentBehavior: Bound

import QtQuick

PreviewView {
    id: view

    readonly property real rowHeight: Math.ceil(cellMetrics.height) + Metrics.tableCellPaddingY * 2
    readonly property real tableWidth: file.totalWidth
    property size heldSize: Qt.size(0, 0)
    property int anchorRecord: -1
    property int anchorColumn: 0
    property int cursorRecord: -1
    property int cursorColumn: 0
    property point revealedAt: Qt.point(0, 0)
    readonly property bool hasSelection: view.anchorRecord >= 0
    readonly property int firstRecord: Math.min(view.anchorRecord, view.cursorRecord)
    readonly property int lastRecord: Math.max(view.anchorRecord, view.cursorRecord)
    readonly property int firstColumn: Math.min(view.anchorColumn, view.cursorColumn)
    readonly property int lastColumn: Math.max(view.anchorColumn, view.cursorColumn)
    readonly property bool usable: file.ready && file.recordCount > 0

    readonly property int neededRows: Math.min(file.rows, Math.ceil(Math.max(table.height, view.available.height) / view.rowHeight) + 1)
    readonly property int neededColumns: view.tableWidth > 0 ? file.columnsWithin(Math.max(table.width, view.available.width)) : 0
    property int drawnRows: 0
    property int drawnColumns: 0
    readonly property int topRow: Math.max(0, Math.floor(table.contentY / view.rowHeight))
    readonly property int leftColumn: view.tableWidth > 0 ? file.columnAt(table.contentX) : 0

    component Record: Item {
        id: line

        required property int record
        readonly property bool heading: line.record < file.firstRow

        width: view.tableWidth
        height: view.rowHeight
        x: -Math.round(table.contentX)

        Repeater {
            model: view.drawnColumns

            Rectangle {
                id: cell

                required property int index
                readonly property int record: line.record
                readonly property int column: view.recycled(cell.index, view.leftColumn, view.drawnColumns)
                readonly property string content: file.cellText(cell.record, cell.column)
                readonly property bool selected: view.hasSelection && cell.record >= view.firstRecord && cell.record <= view.lastRecord && cell.column >= view.firstColumn && cell.column <= view.lastColumn
                readonly property bool matched: search.count > 0 && cell.record >= 0 && search.matches(cell.record, cell.column)

                x: view.tableWidth > 0 ? file.columnStart(cell.column) : 0
                width: view.tableWidth > 0 ? file.columnWidth(cell.column) : 0
                height: line.height
                visible: cell.column < file.columns
                color: cell.selected ? view.palette.highlight : cell.matched ? Qt.alpha(DesktopSettings.matchColor, Metrics.matchOpacity) : "transparent"

                Text {
                    anchors.fill: parent
                    anchors.leftMargin: Metrics.tableCellPaddingX
                    anchors.rightMargin: Metrics.tableCellPaddingX
                    horizontalAlignment: file.isRightAligned(cell.record, cell.column) ? Text.AlignRight : Text.AlignLeft
                    verticalAlignment: Text.AlignVCenter
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    maximumLineCount: 1
                    color: cell.selected ? view.palette.highlightedText : view.palette.text
                    font.pointSize: cellMetrics.font.pointSize
                    font.bold: line.heading
                    text: cell.content
                }

                Rectangle {
                    anchors.right: parent.right
                    width: 1
                    height: parent.height
                    color: Qt.alpha(view.palette.text, Metrics.tableLineOpacity)
                }
            }
        }

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: Qt.alpha(view.palette.text, Metrics.tableLineOpacity)
        }
    }

    function recycled(slot: int, first: int, slots: int): int {
        return first + ((slot - first) % slots + slots) % slots;
    }

    function selectedText(): string {
        return view.hasSelection ? file.textBetween(view.firstRecord, view.firstColumn, view.lastRecord, view.lastColumn) : "";
    }

    function copyText() {
        const selected = view.selectedText();
        const text = selected !== "" ? selected : file.wholeText();
        if (text !== "") {
            view.copyRequested(text, selected === "" && file.tooLargeToCopy ? qsTr("Only the first %1 MiB").arg(file.copyLimitMebibytes) : "");
        }
    }

    function clearSelection() {
        view.anchorRecord = -1;
        view.cursorRecord = -1;
    }

    function selectCells(firstRecord: int, firstColumn: int, lastRecord: int, lastColumn: int) {
        view.anchorRecord = firstRecord;
        view.anchorColumn = firstColumn;
        view.cursorRecord = lastRecord;
        view.cursorColumn = lastColumn;
        search.startFrom(view.firstRecord, view.firstColumn);
    }

    function selectAll() {
        if (view.usable) {
            view.selectCells(0, 0, file.recordCount - 1, file.columns - 1);
        }
    }

    function recordAt(y: real): int {
        const row = Math.floor((table.contentY + y - table.y) / view.rowHeight);
        const top = Math.floor(table.contentY / view.rowHeight);
        return file.firstRow + Math.max(top, Math.min(file.rows - 1, row));
    }

    function columnAt(x: real): int {
        return file.columnAt(table.contentX + Math.max(0, Math.min(table.width - 1, x)));
    }

    function moveCursor(x: real, y: real, extend: bool) {
        if (!view.usable) {
            return;
        }
        const column = view.columnAt(x);
        const inHeader = file.firstRow > 0 && y >= 0 && y < table.y && (!extend || view.anchorRecord === 0 || table.contentY <= 0);
        const record = inHeader ? 0 : view.recordAt(Math.min(y, table.y + table.height - 1));
        if (extend) {
            view.selectCells(view.anchorRecord, view.anchorColumn, record, column);
        } else {
            view.selectCells(record, column, record, column);
        }
    }

    function selectRecordAt(y: real) {
        if (!view.usable) {
            return;
        }
        const record = file.firstRow > 0 && y < table.y ? 0 : view.recordAt(y);
        view.selectCells(record, 0, record, file.columns - 1);
    }

    function nextMatch() {
        search.next();
    }

    function previousMatch() {
        search.previous();
    }

    function selectMatch() {
        view.anchorRecord = search.currentPiece;
        view.cursorRecord = search.currentPiece;
        view.anchorColumn = search.currentStart;
        view.cursorColumn = search.currentStart;
        view.revealMatch();
    }

    function revealMatch() {
        if (search.currentPiece < 0 || table.height <= 0) {
            return;
        }
        const row = search.currentPiece - file.firstRow;
        const top = row * view.rowHeight;
        if (row >= 0 && (top < table.contentY || top + view.rowHeight > table.contentY + table.height)) {
            keyScroller.scrollBy(top - table.height * Metrics.matchRevealFraction - table.contentY);
        }
        const left = file.columnStart(search.currentStart);
        const right = left + file.columnWidth(search.currentStart);
        if (left < table.contentX || right > table.contentX + table.width) {
            keyScroller.scrollByX(left - Math.max(0, table.width - (right - left)) * Metrics.matchRevealFraction - table.contentX);
        }
        view.revealedAt = Qt.point(table.contentX, table.contentY);
    }

    function keepMatchInView() {
        if (search.current >= 0 && table.contentX === view.revealedAt.x && table.contentY === view.revealedAt.y) {
            view.revealMatch();
        }
    }

    function applyZoom(level: real, x: real, y: real) {
        const inside = y - table.y;
        const down = (table.contentY + inside) / view.rowHeight;
        const column = view.columnAt(x);
        const across = (table.contentX + x - file.columnStart(column)) / Math.max(1, file.columnWidth(column));
        view.chosenZoom = level;
        keyScroller.scrollBy(down * view.rowHeight - (inside > 0 ? y - table.y : inside) - table.contentY);
        keyScroller.scrollByX(file.columnStart(column) + across * file.columnWidth(column) - x - table.contentX);
    }

    onSearchTextChanged: {
        if (view.searchText === "" && view.searching) {
            view.clearSelection();
        } else if (search.query === "") {
            if (view.hasSelection) {
                search.startFrom(view.firstRecord, view.firstColumn);
            } else if (table.contentY > 0) {
                search.startFrom(view.recordAt(table.y), 0);
            } else {
                search.startFrom(0, 0);
            }
        }
        search.query = view.searchText;
    }
    onNeededRowsChanged: view.drawnRows = Math.max(view.drawnRows, view.neededRows)
    onNeededColumnsChanged: view.drawnColumns = Math.max(view.drawnColumns, view.neededColumns)
    onWidthChanged: followTimer.restart()
    onHeightChanged: followTimer.restart()

    searchable: view.usable
    matchCount: search.count
    matchIndex: search.current
    ready: file.ready
    error: file.error
    copiesText: file.ready
    zoomable: view.usable
    keepsZoom: true
    chosenZoom: view.keptZoom
    zoomStep: Metrics.textZoomStep
    zoomPrecision: Metrics.textZoomPrecision
    minimumZoom: Metrics.textMinimumZoom
    maximumZoom: Metrics.textMaximumZoom
    zoomOrigin: Qt.point(0, table.y)
    onZoomedChanged: view.heldSize = Qt.size(view.preferredWidth, view.preferredHeight)
    preferredWidth: view.heldSize.width > 0 ? view.heldSize.width : view.tableWidth
    preferredHeight: view.heldSize.height > 0 ? view.heldSize.height : view.rowHeight * (file.rows + 1) + (noticeBar.visible ? noticeBar.height : 0)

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

        flickable: table
        lineStep: view.rowHeight * Metrics.linesPerScrollStep
        columnStep: Metrics.panStep
        pageOverlap: view.rowHeight * Metrics.linesKeptOnPageScroll
    }

    FontMetrics {
        id: baseMetrics

        font.pointSize: Metrics.baseFontSize
    }

    FontMetrics {
        id: cellMetrics

        font.pointSize: Metrics.baseFontSize * view.zoomLevel
    }

    TableFile {
        id: file

        font: baseMetrics.font
        scale: view.zoomLevel
        padding: Metrics.tableCellPaddingX
        maximumCellWidth: Metrics.tableCellWidth
        source: view.source
    }

    TableSearch {
        id: search

        tableFile: file
        matchCase: view.searchMatchCase
        onMatchChosen: view.selectMatch()
        onMatchLost: view.clearSelection()
    }

    Rectangle {
        anchors.fill: parent
        color: view.palette.base
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        height: view.rowHeight
        visible: view.usable
        color: Qt.alpha(view.palette.text, Metrics.tableHeaderOpacity)
    }

    Item {
        anchors.fill: parent
        clip: true

        Record {
            record: file.firstRow - 1
            visible: view.usable
        }
    }

    Item {
        anchors.fill: table
        clip: true

        Repeater {
            model: view.drawnRows

            Record {
                id: row

                required property int index
                readonly property int number: view.recycled(row.index, view.topRow, view.drawnRows)

                record: file.firstRow + row.number
                y: Math.round(row.number * view.rowHeight - table.contentY)
                visible: row.number < file.rows
            }
        }
    }

    Flickable {
        id: table

        objectName: "tableFlickable"
        anchors.fill: parent
        anchors.topMargin: view.rowHeight
        anchors.bottomMargin: noticeBar.visible ? noticeBar.height : 0
        contentWidth: Math.max(width, view.tableWidth)
        contentHeight: Math.max(height, view.rowHeight * file.rows)
        boundsBehavior: Flickable.StopAtBounds
    }

    SelectionArea {
        objectName: "tableSelection"
        anchors.fill: parent
        anchors.bottomMargin: noticeBar.visible ? noticeBar.height : 0
        scroller: keyScroller
        horizontalScroll: table.contentWidth > table.width
        cursorShape: Qt.ArrowCursor
        onSelectionStarted: (x, y, extend) => view.moveCursor(x, y, extend && view.hasSelection)
        onSelectionMoved: (x, y) => view.moveCursor(x, y, true)
        onWordRequested: (x, y) => view.moveCursor(x, y, false)
        onLineRequested: (x, y) => view.selectRecordAt(y)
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
            text: view.searchText !== "" ? qsTr("Only the first %L1 rows are shown and searched").arg(file.rows) : qsTr("Only the first %L1 rows are shown").arg(file.rows)
        }
    }
}
