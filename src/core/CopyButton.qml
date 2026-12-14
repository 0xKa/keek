import QtQuick
import QtQuick.Controls
import QtQuick.Shapes

Item {
    id: button

    property bool done: false
    readonly property bool hovered: mouse.containsMouse
    readonly property string label: qsTr("Copy the text")

    signal clicked

    function confirm() {
        button.done = true;
        doneTimer.restart();
    }

    objectName: "copyButton"
    width: Metrics.copyButtonSize
    height: Metrics.copyButtonSize
    ToolTip.visible: button.hovered && !button.done
    ToolTip.delay: Metrics.toolTipDelay
    ToolTip.text: button.label
    Accessible.role: Accessible.Button
    Accessible.name: button.label
    Accessible.onPressAction: button.clicked()

    Rectangle {
        anchors.fill: parent
        radius: Metrics.copyButtonRadius
        color: button.palette.base
    }

    Rectangle {
        anchors.fill: parent
        radius: Metrics.copyButtonRadius
        color: Qt.alpha(button.palette.highlight, mouse.pressed ? Metrics.copyButtonPressedOpacity : button.hovered || button.done ? Metrics.copyButtonHoverOpacity : 0)
    }

    Shape {
        id: copyIcon

        anchors.centerIn: parent
        width: Metrics.copyIconSize
        height: Metrics.copyIconSize
        visible: !button.done
        opacity: button.hovered ? 1 : Metrics.copyButtonRestingOpacity
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: button.palette.highlight
            strokeWidth: Metrics.copyIconStrokeWidth
            fillColor: "transparent"
            joinStyle: ShapePath.RoundJoin

            PathSvg {
                path: "M 6.5 5.5 L 13 5.5 Q 14 5.5 14 6.5 L 14 13.5 Q 14 14.5 13 14.5 L 6.5 14.5 Q 5.5 14.5 5.5 13.5 L 5.5 6.5 Q 5.5 5.5 6.5 5.5 Z M 10.5 3.5 L 10.5 2.5 Q 10.5 1.5 9.5 1.5 L 3 1.5 Q 2 1.5 2 2.5 L 2 10.5 Q 2 11.5 3 11.5 L 4 11.5"
            }
        }
    }

    CheckMark {
        anchors.centerIn: parent
        visible: button.done
    }

    MouseArea {
        id: mouse

        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        onClicked: button.clicked()
    }

    Timer {
        id: doneTimer

        interval: Metrics.copyNoticeDuration
        onTriggered: button.done = false
    }
}
