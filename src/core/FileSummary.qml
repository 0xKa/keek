pragma ComponentBehavior: Bound

import QtQuick

Column {
    id: summary

    property url source
    property string iconName
    property list<string> details
    property bool thumbnails: true
    property string message
    property string messageIcon: "dialog-warning"
    readonly property bool finished: thumbnail.finished
    readonly property LineSelection selection: LineSelection {}

    function selectedText(): string {
        return summary.selection.selectedText();
    }

    spacing: Metrics.detailSpacing

    Item {
        anchors.horizontalCenter: parent.horizontalCenter
        width: Metrics.thumbnailSize
        height: thumbnail.available ? Math.min(Metrics.thumbnailSize, thumbnail.implicitHeight) : Metrics.iconSize

        Thumbnail {
            id: thumbnail

            anchors.fill: parent
            source: summary.thumbnails ? summary.source : ""
            maximumSize: Metrics.thumbnailSize
            visible: thumbnail.available
        }

        FileIcon {
            anchors.centerIn: parent
            width: Metrics.iconSize
            height: Metrics.iconSize
            name: summary.iconName
            visible: !thumbnail.available
        }
    }

    Repeater {
        model: summary.details

        SelectableLine {
            id: detail

            required property string modelData
            required property int index

            anchors.horizontalCenter: summary.horizontalCenter
            selection: summary.selection
            opacity: detail.index === 0 ? 1 : Metrics.mutedOpacity
            font.pointSize: detail.index === 0 ? Metrics.messageFontSize : Metrics.detailFontSize
            content: detail.modelData
        }
    }

    Item {
        width: 1
        height: Metrics.sectionSpacing - summary.spacing * 2
        visible: summary.message !== ""
    }

    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: Metrics.detailSpacing
        visible: summary.message !== ""

        FileIcon {
            anchors.verticalCenter: parent.verticalCenter
            width: Metrics.messageIconSize
            height: Metrics.messageIconSize
            name: summary.message !== "" ? summary.messageIcon : ""
        }

        SelectableLine {
            id: messageText

            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(messageText.implicitWidth, Metrics.messageWidth)
            wrapMode: TextEdit.WordWrap
            selection: summary.selection
            font.pointSize: Metrics.messageFontSize
            content: summary.message
        }
    }
}
