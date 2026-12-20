pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes

Rectangle {
    id: list

    required property LineSelection selection
    property var entries: []
    property int moreEntries: 0
    property string parentName: ""
    property string parentIconName: "folder"
    readonly property bool nested: list.parentName !== ""
    readonly property int entryDepth: list.nested ? 1 : 0

    component Chevron: Shape {
        id: chevron

        property bool expanded: false

        width: Metrics.entryChevronSize
        height: Metrics.entryChevronSize
        rotation: chevron.expanded ? 90 : 0
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: list.palette.text
            strokeWidth: 1.5
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            startX: chevron.width * 0.35
            startY: chevron.height * 0.15

            PathLine {
                x: chevron.width * 0.7
                y: chevron.height * 0.5
            }
            PathLine {
                x: chevron.width * 0.35
                y: chevron.height * 0.85
            }
        }
    }

    component EntryRow: Row {
        id: row

        property int depth: 0
        property bool folder: false
        property bool expanded: false
        property string iconName
        property string name

        height: Metrics.entryHeight
        spacing: Metrics.entryPadding
        leftPadding: row.depth * Metrics.entryIndent

        Item {
            anchors.verticalCenter: parent.verticalCenter
            width: Metrics.entryChevronSize
            height: Metrics.entryChevronSize

            Chevron {
                opacity: Metrics.mutedOpacity
                expanded: row.expanded
                visible: row.folder
            }
        }

        FileIcon {
            anchors.verticalCenter: parent.verticalCenter
            width: Metrics.entryIconSize
            height: Metrics.entryIconSize
            name: row.iconName
        }

        SelectableLine {
            anchors.verticalCenter: parent.verticalCenter
            width: entryColumn.width - row.leftPadding - Metrics.entryChevronSize - Metrics.entryIconSize - Metrics.entryPadding * 2
            selection: list.selection
            elided: true
            color: list.palette.text
            font.pointSize: Metrics.detailFontSize
            content: row.name
        }
    }

    width: Metrics.entryListWidth
    height: entryColumn.height + Metrics.entryPadding * 2
    radius: Metrics.cornerRadius
    color: list.palette.base
    visible: list.entries.length > 0 || list.nested

    Rectangle {
        x: entryColumn.x + Math.round(Metrics.entryChevronSize / 2)
        y: entryColumn.y + Metrics.entryHeight
        width: 1
        height: entryColumn.height - Metrics.entryHeight - Math.round(Metrics.entryHeight / 2)
        color: list.palette.text
        opacity: Metrics.entryGuideOpacity
        visible: list.nested && entryColumn.height > Metrics.entryHeight
    }

    Column {
        id: entryColumn

        x: Metrics.entryPadding
        y: Metrics.entryPadding
        width: parent.width - Metrics.entryPadding * 2

        EntryRow {
            folder: true
            expanded: true
            iconName: list.parentIconName
            name: list.parentName
            visible: list.nested
        }

        Repeater {
            model: list.entries

            EntryRow {
                id: entry

                required property var modelData

                depth: list.entryDepth
                folder: entry.modelData.folder
                iconName: entry.modelData.iconName
                name: entry.modelData.name
            }
        }

        Text {
            height: Metrics.entryHeight
            leftPadding: list.entryDepth * Metrics.entryIndent + Metrics.entryChevronSize + Metrics.entryPadding
            verticalAlignment: Text.AlignVCenter
            color: list.palette.text
            opacity: Metrics.mutedOpacity
            font.pointSize: Metrics.detailFontSize
            text: qsTr("and %1 more").arg(list.moreEntries)
            visible: list.moreEntries > 0
        }
    }
}
