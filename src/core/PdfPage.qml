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
    required property real chosenZoom
    required property real settledZoom
    property list<rect> highlights
    readonly property size points: page.document.pagePointSize(page.index)
    readonly property real zoom: page.chosenZoom > 0 ? page.chosenZoom * Metrics.pdfFullScale : page.fitted(page.pageWidth)
    readonly property real renderZoom: page.settledZoom > 0 ? page.settledZoom * Metrics.pdfFullScale : page.fitted(page.targetPageWidth)
    readonly property real renderWidth: Math.round(page.points.width * page.renderZoom) * Screen.devicePixelRatio
    readonly property real renderWidthLimit: page.points.height > 0 ? Math.floor(Math.sqrt(Metrics.pdfPagePixels * page.points.width / page.points.height)) : 0
    readonly property bool loading: image.status === Image.Loading
    readonly property Item paper: sheet

    signal imageReady

    function fitted(width: real): real {
        return page.points.width > 0 ? Math.min(width / page.points.width, Metrics.pdfFullScale) : 0;
    }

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
            sourceSize.width: Math.min(page.renderWidth, page.renderWidthLimit)
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            retainWhileLoading: true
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
