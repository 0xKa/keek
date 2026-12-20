import QtQuick

Rectangle {
    id: marker

    required property Flickable flickable
    property int orientation: Qt.Vertical
    property real startInset: 0
    property real endInset: 0
    readonly property bool vertical: marker.orientation === Qt.Vertical
    readonly property real trackStart: marker.vertical ? marker.flickable.y + marker.startInset : marker.flickable.x + marker.startInset
    readonly property real trackLength: Math.max(0, (marker.vertical ? marker.flickable.height : marker.flickable.width) - marker.startInset - marker.endInset)
    readonly property real position: marker.vertical ? marker.flickable.visibleArea.yPosition : marker.flickable.visibleArea.xPosition
    readonly property real ratio: marker.vertical ? marker.flickable.visibleArea.heightRatio : marker.flickable.visibleArea.widthRatio
    readonly property real thumbLength: Math.max(Metrics.scrollBarMinimumLength, marker.ratio * marker.trackLength)
    readonly property real thumbOffset: marker.ratio < 1 ? (marker.position / (1 - marker.ratio)) * Math.max(0, marker.trackLength - marker.thumbLength) : 0

    x: marker.vertical ? marker.flickable.x + marker.flickable.width - Metrics.scrollBarMargin - Metrics.scrollBarWidth : marker.trackStart + marker.thumbOffset
    y: marker.vertical ? marker.trackStart + marker.thumbOffset : marker.flickable.y + marker.flickable.height - Metrics.scrollBarMargin - Metrics.scrollBarWidth
    width: marker.vertical ? Metrics.scrollBarWidth : marker.thumbLength
    height: marker.vertical ? marker.thumbLength : Metrics.scrollBarWidth
    radius: Metrics.scrollBarWidth / 2
    color: marker.palette.text
    opacity: Metrics.scrollBarOpacity
    visible: marker.ratio < 1 && marker.trackLength > 0
}
