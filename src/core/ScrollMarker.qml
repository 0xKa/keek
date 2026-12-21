import QtQuick

MouseArea {
    id: marker

    required property KeyScroller scroller
    property int orientation: Qt.Vertical
    property real startInset: marker.vertical ? 0 : Metrics.scrollBarAreaSize
    property real grabPoint: 0
    property real draggedOffset: 0
    readonly property Flickable flickable: marker.scroller.flickable
    readonly property bool vertical: marker.orientation === Qt.Vertical
    readonly property real trackLength: Math.max(0, (marker.vertical ? marker.flickable.height : marker.flickable.width) - marker.startInset - Metrics.scrollBarAreaSize)
    readonly property real visibleStart: marker.vertical ? marker.flickable.visibleArea.yPosition : marker.flickable.visibleArea.xPosition
    readonly property real ratio: marker.vertical ? marker.flickable.visibleArea.heightRatio : marker.flickable.visibleArea.widthRatio
    readonly property real thumbLength: Math.min(marker.trackLength, Math.max(Metrics.scrollBarMinimumLength, marker.ratio * marker.trackLength))
    readonly property real travel: marker.trackLength - marker.thumbLength
    readonly property real scrolledOffset: marker.ratio < 1 ? marker.visibleStart / (1 - marker.ratio) * marker.travel : 0
    readonly property real thumbOffset: marker.pressed ? Math.max(0, Math.min(marker.travel, marker.draggedOffset)) : marker.scrolledOffset

    function dragTo(point: real) {
        marker.draggedOffset = point - marker.grabPoint;
        if (marker.travel <= 0) {
            return;
        }
        const fraction = Math.max(0, Math.min(1, marker.draggedOffset / marker.travel));
        if (marker.vertical) {
            marker.scroller.scrollTo(fraction);
        } else {
            marker.scroller.scrollToX(fraction);
        }
    }

    x: marker.flickable.x + (marker.vertical ? marker.flickable.width - Metrics.scrollBarAreaSize : marker.startInset)
    y: marker.flickable.y + (marker.vertical ? marker.startInset : marker.flickable.height - Metrics.scrollBarAreaSize)
    width: marker.vertical ? Metrics.scrollBarAreaSize - Metrics.scrollBarMargin : marker.trackLength
    height: marker.vertical ? marker.trackLength : Metrics.scrollBarAreaSize - Metrics.scrollBarMargin
    visible: marker.ratio < 1 && marker.trackLength > 0
    acceptedButtons: Qt.LeftButton
    hoverEnabled: true
    cursorShape: Qt.ArrowCursor
    onPressed: mouse => {
        const point = marker.vertical ? mouse.y : mouse.x;
        const offset = marker.scrolledOffset;
        marker.flickable.cancelFlick();
        if (point >= offset && point < offset + marker.thumbLength) {
            marker.grabPoint = point - offset;
            marker.draggedOffset = offset;
        } else {
            marker.grabPoint = marker.thumbLength / 2;
            marker.dragTo(point);
        }
    }
    onPositionChanged: mouse => {
        if (marker.pressed) {
            marker.dragTo(marker.vertical ? mouse.y : mouse.x);
        }
    }

    Rectangle {
        x: marker.vertical ? marker.width - Metrics.scrollBarWidth : marker.thumbOffset
        y: marker.vertical ? marker.thumbOffset : marker.height - Metrics.scrollBarWidth
        width: marker.vertical ? Metrics.scrollBarWidth : marker.thumbLength
        height: marker.vertical ? marker.thumbLength : Metrics.scrollBarWidth
        radius: Metrics.scrollBarWidth / 2
        color: marker.palette.text
        opacity: marker.containsMouse || marker.pressed ? Metrics.scrollBarActiveOpacity : Metrics.scrollBarOpacity
    }
}
