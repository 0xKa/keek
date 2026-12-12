import QtQuick
import QtQuick.Window

PreviewView {
    id: view

    readonly property bool sized: info.size.width > 0 && info.size.height > 0
    readonly property real fit: sized ? Math.min(view.width / info.size.width, view.height / info.size.height) : 1
    readonly property real zoom: info.scalable ? fit : Math.min(fit, 1 / Screen.devicePixelRatio)
    readonly property real naturalZoom: !sized ? 0 : info.scalable ? Metrics.vectorImageSize / Math.max(info.size.width, info.size.height) : 1 / Screen.devicePixelRatio
    readonly property real preferredZoom: !sized || view.available.width <= 0 || view.available.height <= 0 ? 0 : Math.min(naturalZoom, view.available.width / info.size.width, view.available.height / info.size.height)
    readonly property real decodeZoom: Math.max(view.zoom, view.preferredZoom)

    preferredWidth: Math.round(info.size.width * view.preferredZoom)
    preferredHeight: Math.round(info.size.height * view.preferredZoom)

    property bool failed: false

    ready: image.status === Image.Ready
    error: view.failed ? qsTr("This image could not be decoded. It may be damaged or in a format that is not supported.") : ""

    ImageInfo {
        id: info

        source: view.source
        onSourceChanged: view.failed = false
    }

    Image {
        id: image

        anchors.centerIn: parent
        width: view.sized ? Math.round(info.size.width * view.zoom) : view.width
        height: view.sized ? Math.round(info.size.height * view.zoom) : view.height
        source: (view.sized && view.decodeZoom > 0) || (view.width > 0 && view.height > 0) ? info.source : ""
        sourceSize: view.sized ? Qt.size(Math.round(info.size.width * view.decodeZoom), Math.round(info.size.height * view.decodeZoom)) : Qt.size(width, height)
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        autoTransform: true
        cache: false
        onStatusChanged: {
            if (image.status === Image.Error) {
                view.failed = true;
            }
        }
    }
}
