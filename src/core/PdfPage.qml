pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Pdf
import QtQuick.Window

Item {
    id: page

    required property int index
    required property PdfDocument document
    required property real pageWidth
    required property real targetPageWidth
    property list<rect> highlights
    readonly property size points: page.document.pagePointSize(page.index)
    readonly property real zoom: page.points.width > 0 ? Math.min(page.pageWidth / page.points.width, Metrics.pdfMaximumZoom) : 0
    readonly property real renderZoom: page.points.width > 0 ? Math.min(page.targetPageWidth / page.points.width, Metrics.pdfMaximumZoom) : 0
    readonly property Item paper: sheet

    signal imageReady

    height: Math.round(page.points.height * page.zoom)

    Rectangle {
        id: sheet

        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.round(page.points.width * page.zoom)
        height: parent.height
        color: "white"

        PdfPageImage {
            id: image

            anchors.fill: parent
            document: page.document
            currentFrame: page.index
            sourceSize.width: Math.round(page.points.width * page.renderZoom) * Screen.devicePixelRatio
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            cache: false

            onStatusChanged: {
                if (image.status === Image.Ready) {
                    page.imageReady();
                }
            }
        }

        Repeater {
            model: page.highlights

            Rectangle {
                id: highlight

                required property rect modelData

                x: highlight.modelData.x * page.zoom
                y: highlight.modelData.y * page.zoom
                width: highlight.modelData.width * page.zoom
                height: highlight.modelData.height * page.zoom
                color: page.palette.highlight
                opacity: Metrics.pdfSelectionOpacity
            }
        }
    }
}
