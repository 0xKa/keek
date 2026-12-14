import QtQuick

MouseArea {
    id: area

    required property KeyScroller scroller
    property point pointer: Qt.point(0, 0)
    property point pressPoint: Qt.point(0, 0)
    property bool holdingSelection: false

    signal selectionStarted(real x, real y, bool extend)
    signal selectionMoved(real x, real y)
    signal wordRequested(real x, real y)
    signal lineRequested(real x, real y)

    function near(x: real, y: real): bool {
        return Math.abs(x - area.pressPoint.x) + Math.abs(y - area.pressPoint.y) < DesktopSettings.dragDistance;
    }

    acceptedButtons: Qt.LeftButton
    cursorShape: Qt.IBeamCursor
    onPressed: mouse => {
        const tripleClick = tripleClickTimer.running && area.near(mouse.x, mouse.y);
        tripleClickTimer.stop();
        area.pointer = Qt.point(mouse.x, mouse.y);
        area.pressPoint = area.pointer;
        area.holdingSelection = tripleClick;
        if (tripleClick) {
            area.lineRequested(mouse.x, mouse.y);
        } else {
            area.selectionStarted(mouse.x, mouse.y, (mouse.modifiers & Qt.ShiftModifier) !== 0);
        }
    }
    onPositionChanged: mouse => {
        area.pointer = Qt.point(mouse.x, mouse.y);
        if (area.holdingSelection && area.near(mouse.x, mouse.y)) {
            return;
        }
        area.holdingSelection = false;
        area.selectionMoved(mouse.x, mouse.y);
    }
    onDoubleClicked: mouse => {
        if (area.holdingSelection) {
            return;
        }
        area.wordRequested(mouse.x, mouse.y);
        area.holdingSelection = true;
        tripleClickTimer.restart();
    }

    Timer {
        id: tripleClickTimer

        interval: DesktopSettings.doubleClickInterval
    }

    Timer {
        interval: Metrics.selectionScrollInterval
        repeat: true
        running: area.pressed && (area.pointer.y < 0 || area.pointer.y >= area.height)
        onTriggered: {
            const y = area.pointer.y;
            area.scroller.scrollBy(y < 0 ? Math.max(y, -Metrics.selectionScrollMaximumStep) : Math.min(y - area.height, Metrics.selectionScrollMaximumStep));
            area.selectionMoved(area.pointer.x, y);
        }
    }
}
