import QtQuick

MouseArea {
    id: area

    required property KeyScroller scroller
    property bool horizontalScroll: false
    property real leftScrollEdge: 0
    property real horizontalWheelStep: 0
    property real verticalWheelStep: 0
    property point pointer: Qt.point(0, 0)
    property point pressPoint: Qt.point(0, 0)
    property bool holdingSelection: false
    readonly property bool pastLeft: area.pointer.x < 0 || (area.pointer.x < area.leftScrollEdge && area.pressPoint.x >= area.leftScrollEdge)
    readonly property bool pastRight: area.pointer.x >= area.width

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
    onWheel: wheel => {
        if (!area.horizontalScroll) {
            wheel.accepted = false;
            return;
        }
        if ((wheel.modifiers & Qt.ShiftModifier) !== 0) {
            const pixel = wheel.pixelDelta.x !== 0 ? wheel.pixelDelta.x : wheel.pixelDelta.y;
            const angle = wheel.angleDelta.x !== 0 ? wheel.angleDelta.x : wheel.angleDelta.y;
            const delta = pixel !== 0 ? pixel : angle / 120 * area.horizontalWheelStep;
            area.scroller.scrollByX(-delta);
            wheel.accepted = true;
            return;
        }
        if (wheel.pixelDelta.x !== 0 || wheel.angleDelta.x !== 0) {
            const deltaX = wheel.pixelDelta.x !== 0 ? wheel.pixelDelta.x : wheel.angleDelta.x / 120 * area.horizontalWheelStep;
            area.scroller.scrollByX(-deltaX);
            if (wheel.pixelDelta.y !== 0 || wheel.angleDelta.y !== 0) {
                const deltaY = wheel.pixelDelta.y !== 0 ? wheel.pixelDelta.y : wheel.angleDelta.y / 120 * area.verticalWheelStep;
                area.scroller.scrollBy(-deltaY);
            }
            wheel.accepted = true;
            return;
        }
        wheel.accepted = false;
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
