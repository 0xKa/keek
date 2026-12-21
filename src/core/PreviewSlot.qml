import QtQuick

Item {
    id: slot

    required property Controller controller
    property size available: Qt.size(0, 0)
    property bool current: false
    property bool controlHeld: false
    property bool searching: false
    property string searchText
    property bool searchMatchCase: false
    property url source
    property string fileError
    property string notice
    property string fragment
    property string component
    property size heldSize: Qt.size(0, 0)
    property bool frozen: false
    property size frozenSize: Qt.size(0, 0)

    readonly property PreviewView view: loader.item as PreviewView
    readonly property bool loaded: slot.component !== ""
    readonly property bool ready: slot.view ? slot.view.ready : false
    readonly property string error: slot.view ? slot.view.error : ""
    readonly property bool failed: slot.error !== ""
    readonly property bool hasPreference: slot.view !== null && !slot.failed && slot.view.preferredWidth > 0 && slot.view.preferredHeight > 0
    readonly property bool sized: slot.view !== null && (slot.failed || slot.hasPreference || slot.ready)
    readonly property bool presentable: slot.sized && (slot.failed || slot.view.presentable)

    function load(source: url, component: string, fileError: string, notice: string, keptZoom: real, fragment: string, heldSize: size) {
        slot.clear();
        slot.source = source;
        slot.fileError = fileError;
        slot.notice = notice;
        slot.fragment = fragment;
        slot.component = component;
        slot.heldSize = heldSize;
        loader.setSource(component + ".qml", {
            controller: slot.controller,
            source: source,
            fileError: fileError,
            notice: notice,
            fragment: fragment,
            keptZoom: keptZoom,
            current: slot.current,
            available: slot.available
        });
    }

    function freeze() {
        slot.frozenSize = Qt.size(slot.width, slot.height);
        slot.frozen = true;
    }

    function clear() {
        slot.frozen = false;
        loader.source = "";
        slot.component = "";
        slot.source = "";
        slot.fileError = "";
        slot.notice = "";
        slot.fragment = "";
        slot.heldSize = Qt.size(0, 0);
    }

    Rectangle {
        anchors.fill: parent
        visible: slot.loaded
        color: slot.palette.window
    }

    Loader {
        id: loader

        anchors.fill: parent
    }

    Binding {
        target: slot.view
        property: "current"
        value: slot.current
        when: slot.view !== null
    }

    Binding {
        target: slot.view
        property: "controlHeld"
        value: slot.controlHeld
        when: slot.view !== null
    }

    Binding {
        target: slot.view
        property: "searching"
        value: slot.searching
        when: slot.view !== null
    }

    Binding {
        target: slot.view
        property: "searchMatchCase"
        value: slot.searchMatchCase
        when: slot.view !== null
    }

    Binding {
        target: slot.view
        property: "searchText"
        value: slot.searchText
        when: slot.view !== null
    }

    Binding {
        target: slot.view
        property: "available"
        value: slot.available
        when: slot.view !== null
    }
}
