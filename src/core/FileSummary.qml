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
    property TextEdit selectedLine: null

    function selectedText(): string {
        return summary.selectedLine !== null ? summary.selectedLine.selectedText : "";
    }

    function claimSelection(line: TextEdit) {
        if (summary.selectedLine !== null && summary.selectedLine !== line) {
            summary.selectedLine.deselect();
        }
        summary.selectedLine = line;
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

        TextEdit {
            id: detail

            required property string modelData
            required property int index

            anchors.horizontalCenter: parent.horizontalCenter
            color: summary.palette.windowText
            selectionColor: summary.palette.highlight
            selectedTextColor: summary.palette.highlightedText
            opacity: detail.index === 0 ? 1 : Metrics.mutedOpacity
            font.pointSize: detail.index === 0 ? Metrics.messageFontSize : Metrics.detailFontSize
            textFormat: TextEdit.PlainText
            readOnly: true
            selectByMouse: true
            activeFocusOnPress: false
            text: detail.modelData
            onSelectedTextChanged: {
                if (detail.selectedText !== "") {
                    summary.claimSelection(detail);
                }
            }

            TapHandler {
                id: detailTaps

                acceptedButtons: Qt.LeftButton
                onTapped: (eventPoint, button) => {
                    if (detailTaps.tapCount === 3) {
                        detail.selectAll();
                    }
                }
            }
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

        TextEdit {
            id: messageText

            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(messageText.implicitWidth, Metrics.messageWidth)
            wrapMode: TextEdit.WordWrap
            color: summary.palette.windowText
            selectionColor: summary.palette.highlight
            selectedTextColor: summary.palette.highlightedText
            font.pointSize: Metrics.messageFontSize
            textFormat: TextEdit.PlainText
            readOnly: true
            selectByMouse: true
            activeFocusOnPress: false
            text: summary.message
            onSelectedTextChanged: {
                if (messageText.selectedText !== "") {
                    summary.claimSelection(messageText);
                }
            }

            TapHandler {
                id: messageTaps

                acceptedButtons: Qt.LeftButton
                onTapped: (eventPoint, button) => {
                    if (messageTaps.tapCount === 3) {
                        messageText.selectAll();
                    }
                }
            }
        }
    }
}
