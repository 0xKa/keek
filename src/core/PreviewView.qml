import QtQuick

Item {
    id: preview

    property Controller controller: null
    property url source
    property string fileError
    property string notice
    property string fragment
    property bool current: true
    property bool controlHeld: false
    property size available: Qt.size(0, 0)
    property real preferredWidth: 0
    property real preferredHeight: 0
    property bool ready: false
    property bool presentable: preview.ready
    property string error: ""

    property bool locked: false
    property string password
    property bool copiesText: false

    property bool animated: false
    property bool animationPlaying: false
    property int animationFrame: 0

    property bool searchable: false
    property bool searching: false
    property string searchText
    property bool searchMatchCase: false
    property int matchCount: 0
    property int matchIndex: -1
    property bool searchRunning: false

    property bool zoomable: false
    property bool zoomed: false
    property bool keepsZoom: false
    property real keptZoom: 0
    property real chosenZoom: 0
    property real settledZoom: 0
    property real automaticZoom: 1
    property real minimumZoom: 1
    property real maximumZoom: 1
    property real zoomStep: Metrics.zoomStep
    property real zoomPrecision: 0
    property point zoomOrigin: Qt.point(preview.width / 2, preview.height / 2)
    readonly property real exactZoom: preview.chosenZoom > 0 ? preview.chosenZoom : preview.automaticZoom
    readonly property real zoomLevel: preview.zoomPrecision > 0 ? Math.round(preview.exactZoom / preview.zoomPrecision) * preview.zoomPrecision : preview.exactZoom
    readonly property bool zoomSettling: settleTimer.running

    signal copyRequested(text: string, detail: string)
    signal zoomRequested

    function selectedText(): string {
        return "";
    }

    function unlock(password: string) {
        preview.password = password;
    }

    function copyText() {
    }

    function nextMatch() {
    }

    function previousMatch() {
    }

    function applyZoom(level: real, x: real, y: real) {
        preview.chosenZoom = level;
    }

    function sameZoom(first: real, second: real): bool {
        return Math.abs(first - second) <= second * Metrics.zoomTolerance;
    }

    function zoomTo(level: real, x: real, y: real) {
        if (!preview.zoomable) {
            return;
        }
        let target = level > 0 ? Math.max(preview.minimumZoom, Math.min(preview.maximumZoom, level)) : 0;
        if (preview.sameZoom(target, preview.automaticZoom)) {
            target = 0;
        }
        if (target !== preview.chosenZoom) {
            preview.zoomed = true;
            preview.applyZoom(target, x, y);
        }
        preview.zoomRequested();
    }

    function zoomBy(steps: real, x: real, y: real) {
        const from = preview.exactZoom;
        let target = from * Math.pow(preview.zoomStep, steps);
        for (const stop of [1, preview.automaticZoom]) {
            if (!preview.sameZoom(from, stop) && (from - stop) * (target - stop) < 0) {
                target = stop;
            }
        }
        preview.zoomTo(target, x, y);
    }

    onChosenZoomChanged: settleTimer.restart()

    Timer {
        id: settleTimer

        interval: Metrics.zoomSettleDelay
        onTriggered: preview.settledZoom = preview.chosenZoom
    }
}
