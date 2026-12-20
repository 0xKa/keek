import QtQuick

Rectangle {
    id: notice

    property string message
    property string detail
    property int detailElide: Text.ElideMiddle
    property real maximumWidth: Metrics.copyNoticeMaximumWidth
    property bool confirms: true
    property bool shown: false

    function show(message: string, detail: string, detailElide: int) {
        notice.message = message;
        notice.detail = detail;
        notice.detailElide = detailElide;
        notice.confirms = true;
        notice.shown = true;
        hideTimer.restart();
    }

    function showPlain(message: string) {
        notice.show(message, "", Text.ElideNone);
        notice.confirms = false;
    }

    function dismiss() {
        hideTimer.stop();
        notice.shown = false;
    }

    objectName: "copyNotice"
    width: Math.min(notice.maximumWidth, Math.max(heading.implicitWidth, notice.detail !== "" ? Math.ceil(detailMetrics.advanceWidth) : 0) + 2 * Metrics.copyNoticePaddingX)
    height: column.implicitHeight + 2 * Metrics.copyNoticePaddingY
    radius: Metrics.copyNoticeRadius
    color: palette.window
    border.width: 1
    border.color: Qt.alpha(palette.windowText, Metrics.copyNoticeOutlineOpacity)
    opacity: notice.shown ? 1 : 0
    visible: notice.opacity > 0
    Accessible.role: Accessible.AlertMessage
    Accessible.name: notice.detail !== "" ? notice.message + " " + notice.detail : notice.message

    Behavior on opacity {
        NumberAnimation {
            duration: Metrics.revealDuration * DesktopSettings.animationFactor
            easing.type: Easing.OutCubic
        }
    }

    TextMetrics {
        id: detailMetrics

        font: detailText.font
        text: notice.detail
    }

    Timer {
        id: hideTimer

        interval: Metrics.copyNoticeDuration
        onTriggered: notice.shown = false
    }

    Column {
        id: column

        anchors.centerIn: parent
        width: notice.width - 2 * Metrics.copyNoticePaddingX
        spacing: Metrics.copyNoticeLineSpacing

        Row {
            id: heading

            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Metrics.copyNoticeIconSpacing

            CheckMark {
                visible: notice.confirms
                anchors.verticalCenter: parent.verticalCenter
                color: notice.palette.highlight
            }

            Text {
                id: messageText

                text: notice.message
                color: notice.palette.windowText
                font.pointSize: Metrics.detailFontSize
            }
        }

        Text {
            id: detailText

            width: parent.width
            visible: notice.detail !== ""
            text: notice.detail
            color: notice.palette.windowText
            opacity: Metrics.mutedOpacity
            horizontalAlignment: Text.AlignHCenter
            elide: notice.detailElide
            font.pointSize: Metrics.detailFontSize
        }
    }
}
