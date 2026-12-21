import QtQuick

QtObject {
    id: scroller

    required property Flickable flickable
    property real lineStep: 0
    property real columnStep: 0
    property real pageOverlap: 0
    readonly property real wheelStep: Metrics.wheelLinePixels * DesktopSettings.wheelScrollLines

    property real lastWheelTime: 0
    property int lastWheelDirection: 0
    property real wheelMultiplier: 1

    property real lastPadTime: 0
    property real padVelocityX: 0
    property real padVelocityY: 0
    property bool padMomentumSeen: false

    property Binding maxVelocityBinding: Binding {
        target: scroller.flickable
        property: "maximumFlickVelocity"
        value: Metrics.maximumFlickVelocity
        when: scroller.flickable !== null
    }

    property Binding decelerationBinding: Binding {
        target: scroller.flickable
        property: "flickDeceleration"
        value: Metrics.flickDeceleration
        when: scroller.flickable !== null
    }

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

    function stopMotion() {
        scroller.scrollYAnimation.stop();
        scroller.scrollXAnimation.stop();
        scroller.flickable.cancelFlick();
    }

    function scrollBy(distance: real) {
        scroller.scrollYAnimation.stop();
        scroller.flickable.cancelFlick();
        scroller.flickable.contentY = scroller.clampY(scroller.flickable.contentY + distance);
    }

    function scrollByX(distance: real) {
        scroller.scrollXAnimation.stop();
        scroller.flickable.cancelFlick();
        scroller.flickable.contentX = scroller.clampX(scroller.flickable.contentX + distance);
    }

    function acceleratedStep(angle: real): real {
        const now = Date.now();
        const direction = angle > 0 ? 1 : -1;
        if (direction === scroller.lastWheelDirection && now - scroller.lastWheelTime <= Metrics.wheelAccelerationWindow) {
            scroller.wheelMultiplier = Math.min(Metrics.wheelMaximumMultiplier, scroller.wheelMultiplier + Metrics.wheelAccelerationStep);
        } else {
            scroller.wheelMultiplier = 1;
        }
        scroller.lastWheelTime = now;
        scroller.lastWheelDirection = direction;
        return -(angle / 120) * scroller.wheelStep * scroller.wheelMultiplier;
    }

    function smoothScrollBy(distance: real) {
        scroller.flickable.cancelFlick();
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
        scroller.flickable.cancelFlick();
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

    function recordTouchpadDelta(dx: real, dy: real) {
        const now = Date.now();
        const dt = scroller.lastPadTime > 0 ? Math.max(4, Math.min(50, now - scroller.lastPadTime)) : 16;
        const vx = dx * 1000 / dt;
        const vy = dy * 1000 / dt;
        if (scroller.lastPadTime > 0 && now - scroller.lastPadTime <= Metrics.touchpadFlickWindow) {
            scroller.padVelocityX = scroller.padVelocityX * 0.4 + vx * 0.6;
            scroller.padVelocityY = scroller.padVelocityY * 0.4 + vy * 0.6;
        } else {
            scroller.padVelocityX = vx;
            scroller.padVelocityY = vy;
        }
        scroller.lastPadTime = now;
    }

    function releaseTouchpad(canScrollX: bool, canScrollY: bool) {
        const now = Date.now();
        const recent = scroller.lastPadTime > 0 && now - scroller.lastPadTime <= Metrics.touchpadFlickWindow;
        const vx = recent && canScrollX && Math.abs(scroller.padVelocityX) >= Metrics.touchpadMinimumFlickVelocity ? scroller.padVelocityX : 0;
        const vy = recent && canScrollY && Math.abs(scroller.padVelocityY) >= Metrics.touchpadMinimumFlickVelocity ? scroller.padVelocityY : 0;
        scroller.lastPadTime = 0;
        scroller.padVelocityX = 0;
        scroller.padVelocityY = 0;
        if (!scroller.padMomentumSeen && (vx !== 0 || vy !== 0)) {
            scroller.flickable.flick(vx, vy);
        }
        scroller.padMomentumSeen = false;
    }

    function scrollTo(fraction: real) {
        scroller.stopMotion();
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
        scroller.stopMotion();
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
        const isTouchpad = wheel.phase !== Qt.NoScrollPhase || (wheel.device !== null && wheel.device.type === InputDevice.TouchPad);
        if ((wheel.modifiers & Qt.ShiftModifier) !== 0) {
            if (!canScrollX) {
                return false;
            }
            const pixels = wheel.pixelDelta.x !== 0 ? wheel.pixelDelta.x : wheel.pixelDelta.y;
            const angle = wheel.angleDelta.x !== 0 ? wheel.angleDelta.x : wheel.angleDelta.y;
            if (isTouchpad && pixels !== 0) {
                scroller.scrollByX(-pixels * Metrics.touchpadScrollFactor);
            } else if (angle !== 0) {
                scroller.smoothScrollByX(scroller.acceleratedStep(angle));
            }
            return true;
        }
        if (wheel.phase === Qt.ScrollBegin) {
            scroller.stopMotion();
            scroller.lastPadTime = 0;
            scroller.padVelocityX = 0;
            scroller.padVelocityY = 0;
            scroller.padMomentumSeen = false;
            return true;
        }
        if (wheel.phase === Qt.ScrollEnd) {
            scroller.releaseTouchpad(canScrollX, canScrollY);
            return true;
        }
        if (isTouchpad && (wheel.pixelDelta.x !== 0 || wheel.pixelDelta.y !== 0)) {
            const dx = canScrollX ? wheel.pixelDelta.x * Metrics.touchpadScrollFactor : 0;
            const dy = canScrollY ? wheel.pixelDelta.y * Metrics.touchpadScrollFactor : 0;
            if (wheel.phase === Qt.ScrollMomentum) {
                scroller.padMomentumSeen = true;
            } else {
                scroller.recordTouchpadDelta(dx, dy);
            }
            if (dy !== 0) {
                scroller.scrollBy(-dy);
            }
            if (dx !== 0) {
                scroller.scrollByX(-dx);
            }
            return dx !== 0 || dy !== 0;
        }
        let moved = false;
        if (wheel.angleDelta.y !== 0 && canScrollY) {
            scroller.smoothScrollBy(scroller.acceleratedStep(wheel.angleDelta.y));
            moved = true;
        }
        if (wheel.angleDelta.x !== 0 && canScrollX) {
            scroller.smoothScrollByX(scroller.acceleratedStep(wheel.angleDelta.x));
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
