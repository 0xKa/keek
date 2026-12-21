import QtQuick

QtObject {
    id: scroller

    required property Flickable flickable
    property real lineStep: 0
    property real columnStep: 0
    property real pageOverlap: 0

    function scrollBy(distance: real) {
        const area = scroller.flickable;
        const top = area.originY - area.topMargin;
        const bottom = Math.max(top, area.originY + area.contentHeight + area.bottomMargin - area.height);
        area.contentY = Math.max(top, Math.min(bottom, area.contentY + distance));
    }

    function scrollByX(distance: real) {
        const area = scroller.flickable;
        const left = area.originX - area.leftMargin;
        const right = Math.max(left, area.originX + area.contentWidth + area.rightMargin - area.width);
        area.contentX = Math.max(left, Math.min(right, area.contentX + distance));
    }

    function scrollTo(fraction: real) {
        const area = scroller.flickable;
        const list = area as ListView;
        if (list !== null && fraction <= 0) {
            list.positionViewAtBeginning();
            scroller.scrollBy(-list.topMargin);
        } else if (list !== null && fraction >= 1) {
            list.positionViewAtEnd();
            scroller.scrollBy(list.bottomMargin);
        } else {
            const top = area.originY - area.topMargin;
            const bottom = Math.max(top, area.originY + area.contentHeight + area.bottomMargin - area.height);
            area.contentY = top + fraction * (bottom - top);
        }
    }

    function scrollToX(fraction: real) {
        const area = scroller.flickable;
        const left = area.originX - area.leftMargin;
        const right = Math.max(left, area.originX + area.contentWidth + area.rightMargin - area.width);
        area.contentX = left + fraction * (right - left);
    }

    function handleWheel(wheel: WheelEvent): bool {
        if ((wheel.modifiers & Qt.ShiftModifier) === 0) {
            return false;
        }
        const pixels = wheel.pixelDelta.x !== 0 ? wheel.pixelDelta.x : wheel.pixelDelta.y;
        const angle = wheel.angleDelta.x !== 0 ? wheel.angleDelta.x : wheel.angleDelta.y;
        scroller.scrollByX(-(pixels !== 0 ? pixels : angle / 120 * scroller.columnStep));
        return true;
    }

    function handle(event: KeyEvent): bool {
        const area = scroller.flickable;
        const control = (event.modifiers & Qt.ControlModifier) !== 0;
        switch (event.key) {
        case Qt.Key_Down:
            if (!control) {
                return false;
            }
            scroller.scrollBy(scroller.lineStep);
            return true;
        case Qt.Key_Up:
            if (!control) {
                return false;
            }
            scroller.scrollBy(-scroller.lineStep);
            return true;
        case Qt.Key_Left:
        case Qt.Key_Right:
            if (!control || scroller.columnStep <= 0) {
                return false;
            }
            scroller.scrollByX(event.key === Qt.Key_Right ? scroller.columnStep : -scroller.columnStep);
            return true;
        case Qt.Key_PageDown:
            scroller.scrollBy(area.height - scroller.pageOverlap);
            return true;
        case Qt.Key_PageUp:
            scroller.scrollBy(scroller.pageOverlap - area.height);
            return true;
        case Qt.Key_Home:
            scroller.scrollTo(0);
            return true;
        case Qt.Key_End:
            scroller.scrollTo(1);
            return true;
        }
        return false;
    }
}
