import QtQuick

MouseArea {
    id: area

    required property KeyScroller scroller
    property bool horizontalScroll: false
    property real leftScrollEdge: 0
    property bool pointing: false
    property point pointer: Qt.point(0, 0)
    property point pressPoint: Qt.point(0, 0)
    property bool holdingSelection: false
    property bool dragged: false
    readonly property bool pastLeft: area.pointer.x < 0 || (area.pointer.x < area.leftScrollEdge && area.pressPoint.x >= area.leftScrollEdge)
    readonly property bool pastRight: area.pointer.x >= area.width

    signal selectionStarted(real x, real y, bool extend)
    signal selectionMoved(real x, real y)
    signal wordRequested(real x, real y)
    signal lineRequested(real x, real y)
    signal pointerMoved(real x, real y, int modifiers)
    signal pointerExited
    signal pointerClicked(real x, real y, int modifiers)

    function near(x: real, y: real): bool {
        return Math.abs(x - area.pressPoint.x) + Math.abs(y - area.pressPoint.y) < DesktopSettings.dragDistance;
    }

    acceptedButtons: Qt.LeftButton
    hoverEnabled: true
    cursorShape: area.pointing ? Qt.PointingHandCursor : Qt.IBeamCursor
    onPressed: mouse => {
        const tripleClick = tripleClickTimer.running && area.near(mouse.x, mouse.y);
        tripleClickTimer.stop();
        area.pointer = Qt.point(mouse.x, mouse.y);
        area.pressPoint = area.pointer;
        area.holdingSelection = tripleClick;
        area.dragged = false;
        if (tripleClick) {
            area.lineRequested(mouse.x, mouse.y);
        } else {
            area.selectionStarted(mouse.x, mouse.y, (mouse.modifiers & Qt.ShiftModifier) !== 0);
        }
    }
    onPositionChanged: mouse => {
        area.pointer = Qt.point(mouse.x, mouse.y);
        if (!area.pressed) {
            area.pointerMoved(mouse.x, mouse.y, mouse.modifiers);
            return;
        }
        if (!area.near(mouse.x, mouse.y)) {
            area.dragged = true;
        }
        if (area.holdingSelection && area.near(mouse.x, mouse.y)) {
            return;
        }
        area.holdingSelection = false;
        area.selectionMoved(mouse.x, mouse.y);
    }
    onReleased: mouse => {
        if (!area.holdingSelection && !area.dragged && (mouse.modifiers & Qt.ShiftModifier) === 0 && area.near(mouse.x, mouse.y)) {
            area.pointerClicked(mouse.x, mouse.y, mouse.modifiers);
        }
    }
    onExited: area.pointerExited()
    onDoubleClicked: mouse => {
        if (area.holdingSelection) {
            return;
        }
        area.wordRequested(mouse.x, mouse.y);
        area.holdingSelection = true;
        tripleClickTimer.restart();
    }
    onWheel: wheel => {
        wheel.accepted = area.horizontalScroll && area.scroller.handleWheel(wheel);
    }

    Timer {
        id: tripleClickTimer

        interval: DesktopSettings.doubleClickInterval
    }

    Timer {
        interval: Metrics.selectionScrollInterval
        repeat: true
        running: area.pressed && !area.holdingSelection && (area.pointer.y < 0 || area.pointer.y >= area.height || (area.horizontalScroll && (area.pastLeft || area.pastRight)))
        onTriggered: {
            const x = area.pointer.x;
            const y = area.pointer.y;
            if (y < 0) {
                area.scroller.scrollBy(Math.max(y, -Metrics.selectionScrollMaximumStep));
            } else if (y >= area.height) {
                area.scroller.scrollBy(Math.min(y - area.height, Metrics.selectionScrollMaximumStep));
            }
            if (area.horizontalScroll) {
                if (area.pastLeft) {
                    area.scroller.scrollByX(Math.max(x - area.leftScrollEdge, -Metrics.selectionScrollMaximumStep));
                } else if (area.pastRight) {
                    area.scroller.scrollByX(Math.min(x - area.width, Metrics.selectionScrollMaximumStep));
                }
            }
            area.selectionMoved(x, y);
        }
    }
}
