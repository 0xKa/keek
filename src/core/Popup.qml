import QtQuick

Rectangle {
    id: root

    required property Controller controller
    readonly property PreviewView view: content.item as PreviewView
    readonly property bool viewReady: view ? view.ready : false
    property real revealProgress: 0
    readonly property bool contentReady: viewReady && revealProgress >= 1
    readonly property string contentError: view ? view.error : ""
    property size availableSize: Qt.size(Metrics.popupDefaultWidth, Metrics.popupDefaultHeight)
    readonly property bool failed: contentError !== ""
    readonly property bool hasPreference: view !== null && !failed && view.preferredWidth > 0 && view.preferredHeight > 0
    readonly property bool sized: failed || hasPreference || viewReady

    function reveal() {
        if (!root.sized || root.revealProgress >= 1 || revealAnimation.running) {
            return;
        }
        if (DesktopSettings.animationFactor <= 0) {
            root.revealProgress = 1;
            return;
        }
        revealAnimation.start();
    }

    onSizedChanged: root.reveal()
    readonly property real wantedWidth: failed ? errorOverview.implicitWidth : hasPreference ? view.preferredWidth : Metrics.popupDefaultWidth
    readonly property real wantedHeight: (failed ? errorOverview.implicitHeight : hasPreference ? view.preferredHeight : Metrics.popupDefaultHeight) + Metrics.titleHeight
    readonly property size preferredSize: Qt.size(Math.ceil(Math.min(availableSize.width, Math.max(Metrics.popupMinimumWidth, wantedWidth))), Math.ceil(Math.min(availableSize.height, Math.max(Metrics.popupMinimumHeight, wantedHeight))))

    color: palette.window
    focus: true

    Keys.forwardTo: view ? [view] : []
    Keys.onPressed: event => {
        if ((event.modifiers & ~Qt.KeypadModifier) !== Qt.NoModifier) {
            return;
        }
        switch (event.key) {
        case Qt.Key_Up:
        case Qt.Key_Left:
            root.controller.move(-1, event.isAutoRepeat);
            break;
        case Qt.Key_Down:
        case Qt.Key_Right:
            root.controller.move(1, event.isAutoRepeat);
            break;
        case Qt.Key_Space:
        case Qt.Key_Escape:
            if (!event.isAutoRepeat) {
                root.controller.hide();
            }
            break;
        case Qt.Key_Return:
        case Qt.Key_Enter:
            if (!event.isAutoRepeat) {
                root.controller.openCurrentFile();
            }
            break;
        default:
            return;
        }
        event.accepted = true;
    }

    readonly property bool showsPosition: root.controller.count > 1
    readonly property real titleInset: Metrics.margin + (root.showsPosition ? widestPosition.advanceWidth + Metrics.titleSpacing : 0)

    TextMetrics {
        id: widestPosition

        font: position.font
        text: position.format(root.controller.count, root.controller.count)
    }

    Keys.onReleased: event => {
        if (event.isAutoRepeat || (event.modifiers & ~Qt.KeypadModifier) !== Qt.NoModifier) {
            return;
        }
        switch (event.key) {
        case Qt.Key_Up:
        case Qt.Key_Left:
        case Qt.Key_Down:
        case Qt.Key_Right:
            root.controller.settle();
            event.accepted = true;
            break;
        }
    }

    Text {
        id: title

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: root.titleInset
        anchors.rightMargin: root.titleInset
        height: Metrics.titleHeight
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideMiddle
        color: root.palette.windowText
        font.pointSize: Metrics.titleFontSize
        text: root.controller.currentFileName
    }

    Text {
        id: position

        objectName: "position"
        function format(index: int, count: int): string {
            return qsTr("%1 / %2").arg(index).arg(count);
        }

        anchors.right: parent.right
        anchors.rightMargin: Metrics.margin
        anchors.verticalCenter: title.verticalCenter
        visible: root.showsPosition
        color: root.palette.windowText
        opacity: Metrics.mutedOpacity
        font.pointSize: Metrics.titleFontSize
        text: format(root.controller.index + 1, root.controller.count)
    }

    Loader {
        id: content

        anchors.top: title.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        active: root.controller.showing
        source: root.controller.rendererComponent + ".qml"
        opacity: root.failed ? 0 : root.revealProgress
    }

    Connections {
        target: root.controller

        function onPreviewChanged() {
            revealAnimation.stop();
            root.revealProgress = 0;
            Qt.callLater(root.reveal);
        }
    }

    NumberAnimation {
        id: revealAnimation

        target: root
        property: "revealProgress"
        from: 0
        to: 1
        duration: Metrics.revealDuration * DesktopSettings.animationFactor
        easing.type: Easing.OutCubic
    }

    Binding {
        target: root.Window.window
        property: "color"
        value: root.color
        when: root.Window.window !== null
    }

    Binding {
        target: root.view
        property: "controller"
        value: root.controller
        when: root.view !== null
    }

    Binding {
        target: root.view
        property: "source"
        value: root.controller.previewUrl
        when: root.view !== null
    }

    Binding {
        target: root.view
        property: "fileError"
        value: root.controller.fileError
        when: root.view !== null
    }

    Binding {
        target: root.view
        property: "notice"
        value: root.controller.notice
        when: root.view !== null
    }

    Binding {
        target: root.view
        property: "available"
        value: Qt.size(root.availableSize.width, root.availableSize.height - Metrics.titleHeight)
        when: root.view !== null
    }

    FileOverview {
        id: errorOverview

        anchors.fill: content
        source: root.failed ? root.controller.previewUrl : ""
        thumbnails: false
        message: root.contentError
        visible: root.failed
    }
}
