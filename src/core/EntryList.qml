pragma ComponentBehavior: Bound

import QtQuick

Rectangle {
    id: list

    property var entries: []
    property int moreEntries: 0

    width: Metrics.entryListWidth
    height: entryColumn.height + Metrics.entryPadding * 2
    radius: Metrics.cornerRadius
    color: list.palette.base
    visible: list.entries.length > 0

    Column {
        id: entryColumn

        x: Metrics.entryPadding
        y: Metrics.entryPadding
        width: parent.width - Metrics.entryPadding * 2

        Repeater {
            model: list.entries

            Row {
                id: entry

                required property var modelData

                height: Metrics.entryHeight
                spacing: Metrics.entryPadding

                FileIcon {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Metrics.entryIconSize
                    height: Metrics.entryIconSize
                    name: entry.modelData.iconName
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: entryColumn.width - Metrics.entryIconSize - Metrics.entryPadding
                    elide: Text.ElideMiddle
                    color: list.palette.text
                    font.pointSize: Metrics.detailFontSize
                    text: entry.modelData.name
                }
            }
        }

        Text {
            height: Metrics.entryHeight
            verticalAlignment: Text.AlignVCenter
            color: list.palette.text
            opacity: Metrics.mutedOpacity
            font.pointSize: Metrics.detailFontSize
            text: qsTr("and %1 more").arg(list.moreEntries)
            visible: list.moreEntries > 0
        }
    }
}
