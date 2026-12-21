import QtQuick

QtObject {
    id: scroller

    required property Flickable flickable
    property real lineStep: 0
    property real columnStep: 0
    property real pageOverlap: 0
    readonly property real wheelStep: Metrics.wheelLinePixels * DesktopSettings.wheelScrollLines

    property NumberAnimation scrollYAnimation: NumberAnimation {
        target: scroller.flickable
        property: "contentY"
        easing.type: Easing.OutCubic
    }

    property NumberAnimation scrollXAnimation: NumberAnimation {
        target: scroller.flickable
        property: "contentX"
        easing.type: Easing.OutCubic
    }

    function clampY(value: real): real {
        const area = scroller.flickable;
        const top = area.originY - area.topMargin;
        const bottom = Math.max(top, area.originY + area.contentHeight + area.bottomMargin - area.height);
        return Math.max(top, Math.min(bottom, value));
    }

    function clampX(value: real): real {
        const area = scroller.flickable;
        const left = area.originX - area.leftMargin;
        const right = Math.max(left, area.originX + area.contentWidth + area.rightMargin - area.width);
        return Math.max(left, Math.min(right, value));
    }

    function scrollBy(distance: real) {
        scroller.scrollYAnimation.stop();
        scroller.flickable.contentY = scroller.clampY(scroller.flickable.contentY + distance);
    }

    function scrollByX(distance: real) {
        scroller.scrollXAnimation.stop();
        scroller.flickable.contentX = scroller.clampX(scroller.flickable.contentX + distance);
    }

    function smoothScrollBy(distance: real) {
        const duration = Metrics.wheelScrollDuration * DesktopSettings.animationFactor;
        if (duration <= 0) {
            scroller.scrollBy(distance);
            return;
        }
        const area = scroller.flickable;
        const base = scroller.scrollYAnimation.running ? scroller.scrollYAnimation.to : area.contentY;
        const target = scroller.clampY(base + distance);
        if (target === area.contentY && !scroller.scrollYAnimation.running) {
            return;
        }
        scroller.scrollYAnimation.stop();
        scroller.scrollYAnimation.from = area.contentY;
        scroller.scrollYAnimation.to = target;
        scroller.scrollYAnimation.duration = duration;
        scroller.scrollYAnimation.start();
    }

    function smoothScrollByX(distance: real) {
        const duration = Metrics.wheelScrollDuration * DesktopSettings.animationFactor;
        if (duration <= 0) {
            scroller.scrollByX(distance);
            return;
        }
        const area = scroller.flickable;
        const base = scroller.scrollXAnimation.running ? scroller.scrollXAnimation.to : area.contentX;
        const target = scroller.clampX(base + distance);
        if (target === area.contentX && !scroller.scrollXAnimation.running) {
            return;
        }
        scroller.scrollXAnimation.stop();
        scroller.scrollXAnimation.from = area.contentX;
        scroller.scrollXAnimation.to = target;
        scroller.scrollXAnimation.duration = duration;
        scroller.scrollXAnimation.start();
    }

    function scrollTo(fraction: real) {
        scroller.scrollYAnimation.stop();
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
        scroller.scrollXAnimation.stop();
        const area = scroller.flickable;
        const left = area.originX - area.leftMargin;
        const right = Math.max(left, area.originX + area.contentWidth + area.rightMargin - area.width);
        area.contentX = left + fraction * (right - left);
    }

    function handleWheel(wheel: WheelEvent): bool {
        if ((wheel.modifiers & Qt.ControlModifier) !== 0) {
            return false;
        }
        const area = scroller.flickable;
        const canScrollX = area.flickableDirection !== Flickable.VerticalFlick && area.contentWidth + area.leftMargin + area.rightMargin > area.width;
        const canScrollY = area.contentHeight + area.topMargin + area.bottomMargin > area.height;
        if ((wheel.modifiers & Qt.ShiftModifier) !== 0) {
            if (!canScrollX) {
                return false;
            }
            const pixels = wheel.pixelDelta.x !== 0 ? wheel.pixelDelta.x : wheel.pixelDelta.y;
            const angle = wheel.angleDelta.x !== 0 ? wheel.angleDelta.x : wheel.angleDelta.y;
            if (pixels !== 0) {
                scroller.scrollByX(-pixels * Metrics.touchpadScrollFactor);
            } else if (angle !== 0) {
                scroller.smoothScrollByX(-(angle / 120) * scroller.wheelStep);
            }
            return true;
        }
        if (wheel.pixelDelta.x !== 0 || wheel.pixelDelta.y !== 0) {
            let moved = false;
            if (wheel.pixelDelta.y !== 0 && canScrollY) {
                scroller.scrollBy(-wheel.pixelDelta.y * Metrics.touchpadScrollFactor);
                moved = true;
            }
            if (wheel.pixelDelta.x !== 0 && canScrollX) {
                scroller.scrollByX(-wheel.pixelDelta.x * Metrics.touchpadScrollFactor);
                moved = true;
            }
            return moved;
        }
        if (wheel.phase === Qt.ScrollBegin || wheel.phase === Qt.ScrollEnd) {
            scroller.scrollYAnimation.stop();
            scroller.scrollXAnimation.stop();
            return true;
        }
        let moved = false;
        if (wheel.angleDelta.y !== 0 && canScrollY) {
            scroller.smoothScrollBy(-(wheel.angleDelta.y / 120) * scroller.wheelStep);
            moved = true;
        }
        if (wheel.angleDelta.x !== 0 && canScrollX) {
            scroller.smoothScrollByX(-(wheel.angleDelta.x / 120) * scroller.wheelStep);
            moved = true;
        }
        return moved;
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
