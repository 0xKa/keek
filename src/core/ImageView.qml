pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window

PreviewView {
    id: view

    readonly property bool sized: info.size.width > 0 && info.size.height > 0
    readonly property real fullScale: !sized ? 0 : info.scalable ? Metrics.vectorImageSize / Math.max(info.size.width, info.size.height) : 1 / Screen.devicePixelRatio
    readonly property real fit: sized ? Math.min(view.width / info.size.width, view.height / info.size.height) : 1
    readonly property real automaticScale: info.scalable ? fit : Math.min(fit, fullScale)
    readonly property real imageScale: view.chosenZoom > 0 ? view.chosenZoom * view.fullScale : view.automaticScale
    readonly property real preferredScale: !sized || view.available.width <= 0 || view.available.height <= 0 ? 0 : Math.min(fullScale, view.available.width / info.size.width, view.available.height / info.size.height)
    readonly property real wantedPixelScale: (view.settledZoom > 0 ? view.settledZoom * view.fullScale : Math.max(view.automaticScale, view.preferredScale)) * Screen.devicePixelRatio
    readonly property real pixelScaleLimit: info.scalable ? Metrics.vectorImagePixels / Math.max(info.size.width, info.size.height) : 1
    readonly property real pixelScale: Math.min(view.wantedPixelScale, view.pixelScaleLimit, view.decodableScale)
    readonly property bool pannable: pan.contentWidth > pan.width || pan.contentHeight > pan.height
    property real decodableScale: Infinity
    property real decodedScale: 0

    preferredWidth: Math.round(info.size.width * view.preferredScale)
    preferredHeight: Math.round(info.size.height * view.preferredScale)

    property bool failed: false
    property bool playing: MediaSettings.autoplay && DesktopSettings.animationFactor > 0
    property int finishedPasses: 0
    readonly property AnimatedImage animation: animationLoader.item as AnimatedImage
    readonly property bool animationReady: view.animation !== null && view.animation.status === Image.Ready

    function togglePlaying() {
        view.playing = !view.playing;
    }

    function finishPass() {
        view.finishedPasses += 1;
        if (info.repeats >= 0 && view.finishedPasses > info.repeats) {
            view.finishedPasses = 0;
            view.playing = false;
        }
    }

    function applyZoom(level: real, x: real, y: real) {
        const across = Math.max(0, Math.min(1, (pan.contentX + x - image.x) / image.width));
        const down = Math.max(0, Math.min(1, (pan.contentY + y - image.y) / image.height));
        view.chosenZoom = level;
        keyScroller.scrollByX(image.x + across * image.width - x - pan.contentX);
        keyScroller.scrollBy(image.y + down * image.height - y - pan.contentY);
    }

    animated: view.animationReady
    animationPlaying: view.animationReady && !view.animation.paused
    animationFrame: view.animationReady ? view.animation.currentFrame : 0
    ready: (info.animated ? view.animationReady : image.status === Image.Ready) && !view.zoomSettling
    error: view.failed ? qsTr("This image could not be decoded. It may be damaged or in a format that is not supported.") : ""
    zoomable: view.sized && (view.animationReady || view.decodedScale > 0) && view.width > 0 && view.height > 0
    automaticZoom: view.fullScale > 0 ? view.automaticScale / view.fullScale : 1
    minimumZoom: Math.min(view.automaticZoom, Metrics.imageMinimumZoom)
    maximumZoom: Math.max(view.automaticZoom, info.scalable ? Metrics.vectorMaximumZoom : Metrics.imageMaximumZoom)

    Keys.onPressed: event => {
        if (view.animationReady && event.key === Qt.Key_K && (event.modifiers & ~Qt.KeypadModifier) === Qt.NoModifier) {
            if (!event.isAutoRepeat) {
                view.togglePlaying();
            }
            event.accepted = true;
            return;
        }
        event.accepted = keyScroller.handle(event);
    }

    Timer {
        id: restartTimer

        interval: 0
        onTriggered: {
            if (view.animationReady && !view.animation.playing) {
                view.animation.playing = true;
            }
        }
    }

    KeyScroller {
        id: keyScroller

        flickable: pan
        lineStep: Metrics.panStep
        columnStep: Metrics.panStep
        pageOverlap: Metrics.panStep
    }

    ImageInfo {
        id: info

        source: view.source
        onSourceChanged: view.failed = false
    }

    Flickable {
        id: pan

        objectName: "imageFlickable"
        anchors.fill: parent
        contentWidth: Math.max(width, image.width)
        contentHeight: Math.max(height, image.height)
        interactive: view.pannable
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        Image {
            id: image

            objectName: "previewImage"
            anchors.centerIn: parent
            width: view.sized ? Math.max(1, Math.round(info.size.width * view.imageScale)) : view.width
            height: view.sized ? Math.max(1, Math.round(info.size.height * view.imageScale)) : view.height
            source: view.width > 0 && view.height > 0 && info.source.toString() !== "" && !info.animated ? info.source : ""
            sourceSize: view.sized ? Qt.size(Math.max(1, Math.round(info.size.width * view.pixelScale)), Math.max(1, Math.round(info.size.height * view.pixelScale))) : Qt.size(width, height)
            fillMode: Image.PreserveAspectFit
            smooth: info.scalable || view.exactZoom < Metrics.pixelatedZoom
            asynchronous: true
            retainWhileLoading: true
            autoTransform: true
            cache: false
            onStatusChanged: {
                if (image.status === Image.Ready) {
                    view.decodedScale = view.pixelScale;
                } else if (image.status === Image.Error) {
                    if (view.decodedScale > 0 && view.decodedScale < view.pixelScale) {
                        view.decodableScale = view.decodedScale;
                    } else {
                        view.failed = true;
                    }
                }
            }
        }

        Loader {
            id: animationLoader

            anchors.fill: image
            active: info.animated
            sourceComponent: AnimatedImage {
                objectName: "animatedImage"
                source: info.source
                paused: !view.playing || !view.current
                fillMode: Image.PreserveAspectFit
                smooth: image.smooth
                mipmap: true
                cache: false
                onCurrentFrameChanged: {
                    if (currentFrame === frameCount - 1) {
                        view.finishPass();
                    }
                }
                onStatusChanged: {
                    if (status === Image.Error) {
                        view.failed = true;
                    }
                }
                onPlayingChanged: {
                    if (!playing) {
                        restartTimer.restart();
                    }
                }
            }
        }

        TapHandler {
            acceptedButtons: Qt.LeftButton
            onDoubleTapped: (eventPoint, button) => {
                const point = pan.contentItem.mapToItem(view, eventPoint.position);
                const closer = view.automaticZoom < 1 ? 1 : view.automaticZoom * Metrics.doubleClickZoom;
                view.zoomTo(view.chosenZoom > 0 ? 0 : closer, point.x, point.y);
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.NoButton
        enabled: view.pannable
        cursorShape: pan.dragging ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        onWheel: wheel => {
            wheel.accepted = keyScroller.handleWheel(wheel);
        }
    }

    ScrollMarker {
        objectName: "verticalScrollMarker"
        scroller: keyScroller
    }

    ScrollMarker {
        objectName: "horizontalScrollMarker"
        scroller: keyScroller
        orientation: Qt.Horizontal
    }
}
