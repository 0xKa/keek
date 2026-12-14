pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtMultimedia

PreviewView {
    id: view

    property bool video: true
    property bool stageReady: true
    property bool initialized: false
    readonly property bool muted: view.video ? MediaSettings.videoMuted : MediaSettings.audioMuted
    readonly property bool loaded: mediaPlayer.mediaStatus !== MediaPlayer.NoMedia && mediaPlayer.mediaStatus !== MediaPlayer.LoadingMedia && mediaPlayer.mediaStatus !== MediaPlayer.InvalidMedia
    readonly property bool failed: mediaPlayer.error !== MediaPlayer.NoError || mediaPlayer.mediaStatus === MediaPlayer.InvalidMedia || (view.loaded && (view.video ? !mediaPlayer.hasVideo : !mediaPlayer.hasAudio))
    default property alias content: stage.data
    readonly property MediaPlayer player: mediaPlayer
    readonly property string title: mediaPlayer.metaData.stringValue(MediaMetaData.Title)
    readonly property string artist: mediaPlayer.metaData.stringValue(MediaMetaData.ContributingArtist) || mediaPlayer.metaData.stringValue(MediaMetaData.AlbumArtist)
    readonly property string album: mediaPlayer.metaData.stringValue(MediaMetaData.AlbumTitle)

    function formatTime(ms: real): string {
        const total = Math.max(0, Math.floor(ms / 1000));
        const hours = Math.floor(total / 3600);
        const minutes = Math.floor(total / 60) % 60;
        const seconds = String(total % 60).padStart(2, "0");
        return hours > 0 ? `${hours}:${String(minutes).padStart(2, "0")}:${seconds}` : `${minutes}:${seconds}`;
    }

    function togglePlaying() {
        if (mediaPlayer.playbackState === MediaPlayer.PlayingState) {
            mediaPlayer.pause();
        } else {
            mediaPlayer.play();
        }
    }

    function toggleMuted() {
        if (view.video) {
            MediaSettings.videoMuted = !MediaSettings.videoMuted;
        } else {
            MediaSettings.audioMuted = !MediaSettings.audioMuted;
        }
    }

    function start() {
        if (mediaPlayer.source.toString() === "") {
            return;
        }
        if (MediaSettings.autoplay && view.current) {
            mediaPlayer.play();
        } else {
            mediaPlayer.pause();
        }
    }

    function seekBy(ms: real) {
        mediaPlayer.position = Math.max(0, Math.min(mediaPlayer.duration, mediaPlayer.position + ms));
    }

    function giveUp() {
        if (view.controller && view.source.toString() === view.controller.previewUrl.toString()) {
            view.controller.useFallback(view.video ? qsTr("This video cannot be played. It may need a codec that is not installed.") : qsTr("This audio file cannot be played. It may need a codec that is not installed."));
        }
    }

    ready: view.loaded && !view.failed && view.stageReady
    onCurrentChanged: {
        if (view.current) {
            view.start();
        } else {
            mediaPlayer.pause();
        }
    }
    onFailedChanged: {
        if (view.failed) {
            view.giveUp();
        }
    }

    Keys.onPressed: event => {
        const shift = event.modifiers === Qt.ShiftModifier;
        const plain = (event.modifiers & ~Qt.KeypadModifier) === Qt.NoModifier;
        if (plain && event.key === Qt.Key_K) {
            if (!event.isAutoRepeat) {
                view.togglePlaying();
            }
        } else if (plain && event.key === Qt.Key_M) {
            if (!event.isAutoRepeat) {
                view.toggleMuted();
            }
        } else if (shift && event.key === Qt.Key_Left) {
            view.seekBy(-Metrics.seekStepMs);
        } else if (shift && event.key === Qt.Key_Right) {
            view.seekBy(Metrics.seekStepMs);
        } else {
            return;
        }
        event.accepted = true;
    }

    MediaPlayer {
        id: mediaPlayer

        objectName: "player"
        source: view.source
        audioOutput: AudioOutput {
            muted: view.muted
        }
        onSourceChanged: {
            if (view.initialized) {
                view.start();
            }
        }
        Component.onCompleted: {
            view.initialized = true;
            view.start();
        }
    }

    Item {
        id: stage

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: controls.top
    }

    Rectangle {
        id: controls

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Metrics.controlBarHeight
        color: view.palette.window

        Row {
            id: controlRow

            anchors.fill: parent
            anchors.leftMargin: Metrics.resizeCornerSize
            anchors.rightMargin: Metrics.resizeCornerSize
            spacing: Metrics.entryPadding

            ToolButton {
                id: playButton

                anchors.verticalCenter: parent.verticalCenter
                focusPolicy: Qt.NoFocus
                icon.color: view.palette.windowText
                icon.name: mediaPlayer.playbackState === MediaPlayer.PlayingState ? "media-playback-pause" : "media-playback-start"
                onClicked: view.togglePlaying()
            }

            Label {
                id: elapsed

                anchors.verticalCenter: parent.verticalCenter
                width: Metrics.timeLabelWidth
                horizontalAlignment: Text.AlignRight
                color: view.palette.windowText
                text: view.formatTime(mediaPlayer.position)
            }

            Slider {
                anchors.verticalCenter: parent.verticalCenter
                width: controlRow.width - playButton.width - elapsed.width - remaining.width - muteButton.width - controlRow.spacing * 4
                focusPolicy: Qt.NoFocus
                from: 0
                to: Math.max(1, mediaPlayer.duration)
                value: mediaPlayer.position
                enabled: mediaPlayer.seekable
                onMoved: mediaPlayer.position = value
            }

            Label {
                id: remaining

                anchors.verticalCenter: parent.verticalCenter
                width: Metrics.timeLabelWidth
                color: view.palette.windowText
                text: view.formatTime(mediaPlayer.duration)
            }

            ToolButton {
                id: muteButton

                anchors.verticalCenter: parent.verticalCenter
                focusPolicy: Qt.NoFocus
                icon.color: view.palette.windowText
                icon.name: view.muted ? "audio-volume-muted" : "audio-volume-high"
                onClicked: view.toggleMuted()
            }
        }
    }
}
