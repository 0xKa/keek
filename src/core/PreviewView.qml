import QtQuick

Item {
    id: preview

    property Controller controller: null
    property url source
    property string fileError
    property string notice
    property bool current: true
    property size available: Qt.size(0, 0)
    property real preferredWidth: 0
    property real preferredHeight: 0
    property bool ready: false
    property bool presentable: preview.ready
    property string error: ""

    property bool copiesText: false

    signal copyRequested(text: string, detail: string)

    function selectedText(): string {
        return "";
    }

    function copyText() {
    }
}
