import QtQuick

Item {
    id: slot

    required property Controller controller
    property size available: Qt.size(0, 0)
    property bool current: false
    property url source
    property string fileError
    property string notice
    property string component

    readonly property PreviewView view: loader.item as PreviewView
    readonly property bool loaded: slot.component !== ""
    readonly property bool ready: slot.view ? slot.view.ready : false
    readonly property string error: slot.view ? slot.view.error : ""
    readonly property bool failed: slot.error !== ""
    readonly property bool hasPreference: slot.view !== null && !slot.failed && slot.view.preferredWidth > 0 && slot.view.preferredHeight > 0
    readonly property bool sized: slot.view !== null && (slot.failed || slot.hasPreference || slot.ready)
    readonly property bool presentable: slot.sized && (slot.failed || slot.view.presentable)

    function load(source: url, component: string, fileError: string, notice: string) {
        slot.clear();
        slot.source = source;
        slot.fileError = fileError;
        slot.notice = notice;
        slot.component = component;
        loader.setSource(component + ".qml", {
            controller: slot.controller,
            source: source,
            fileError: fileError,
            notice: notice,
            current: slot.current,
            available: slot.available
        });
    }

    function clear() {
        loader.source = "";
        slot.component = "";
        slot.source = "";
        slot.fileError = "";
        slot.notice = "";
    }

    Loader {
        id: loader

        anchors.fill: parent
    }

    Binding {
        target: slot.view
        property: "controller"
        value: slot.controller
        when: slot.view !== null
    }

    Binding {
        target: slot.view
        property: "source"
        value: slot.source
        when: slot.view !== null
    }

    Binding {
        target: slot.view
        property: "fileError"
        value: slot.fileError
        when: slot.view !== null
    }

    Binding {
        target: slot.view
        property: "notice"
        value: slot.notice
        when: slot.view !== null
    }

    Binding {
        target: slot.view
        property: "current"
        value: slot.current
        when: slot.view !== null
    }

    Binding {
        target: slot.view
        property: "available"
        value: slot.available
        when: slot.view !== null
    }
}
