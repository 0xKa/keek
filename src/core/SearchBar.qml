pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

Rectangle {
    id: bar

    required property int count
    required property int current
    required property bool running
    required property bool matchCase
    property alias query: field.text
    readonly property string selectedQuery: field.selectedText

    signal queryEdited(query: string)
    signal keyPressed(event: KeyEvent)
    signal matchCaseToggled
    signal previousRequested
    signal nextRequested
    signal closeRequested

    function focusField() {
        field.forceActiveFocus();
    }

    function selectQuery() {
        field.selectAll();
    }

    function result(): string {
        if (field.text === "") {
            return "";
        }
        if (bar.count === 0) {
            return bar.running ? qsTr("Searching…") : qsTr("No matches");
        }
        const total = bar.running ? qsTr("%1…").arg(bar.count) : String(bar.count);
        return bar.current >= 0 ? qsTr("%1 of %2").arg(bar.current + 1).arg(total) : qsTr("%1 found").arg(total);
    }

    objectName: "searchBar"
    color: palette.window

    component BarButton: ToolButton {
        id: button

        required property string hint
        required property color tint

        anchors.verticalCenter: parent ? parent.verticalCenter : undefined
        width: Metrics.titleButtonSize
        height: Metrics.titleButtonSize
        focusPolicy: Qt.NoFocus
        display: AbstractButton.IconOnly
        icon.width: Metrics.titleIconSize
        icon.height: Metrics.titleIconSize
        icon.color: button.tint
        ToolTip.visible: button.hovered
        ToolTip.delay: Metrics.toolTipDelay
        ToolTip.text: button.hint
    }

    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        color: Qt.alpha(bar.palette.windowText, Metrics.outlineOpacity)
    }

    Rectangle {
        id: frame

        anchors.left: parent.left
        anchors.right: controls.left
        anchors.leftMargin: Metrics.searchBarPadding
        anchors.rightMargin: Metrics.searchBarSpacing
        anchors.verticalCenter: parent.verticalCenter
        height: Metrics.searchFieldHeight
        radius: Metrics.searchFieldRadius
        color: bar.palette.base
        border.width: 1
        border.color: field.activeFocus ? bar.palette.highlight : Qt.alpha(bar.palette.windowText, Metrics.searchFieldOutlineOpacity)

        TextInput {
            id: field

            objectName: "searchField"
            anchors.fill: parent
            anchors.leftMargin: Metrics.searchBarPadding
            anchors.rightMargin: Metrics.searchBarPadding
            verticalAlignment: TextInput.AlignVCenter
            clip: true
            selectByMouse: true
            color: bar.palette.text
            selectionColor: bar.palette.highlight
            selectedTextColor: bar.palette.highlightedText
            font.pointSize: Metrics.detailFontSize
            Accessible.role: Accessible.EditableText
            Accessible.name: placeholder.text
            Keys.onPressed: event => {
                event.accepted = false;
                bar.keyPressed(event);
            }
            onTextEdited: bar.queryEdited(field.text)
        }

        Text {
            id: placeholder

            anchors.fill: field
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            visible: field.text === "" && !field.inputMethodComposing
            color: bar.palette.text
            opacity: Metrics.placeholderOpacity
            font.pointSize: Metrics.detailFontSize
            text: qsTr("Search in this file")
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.NoButton
            cursorShape: Qt.IBeamCursor
        }
    }

    Row {
        id: controls

        anchors.right: parent.right
        anchors.rightMargin: Metrics.resizeEdgeSize
        anchors.top: parent.top
        anchors.bottom: parent.bottom

        Text {
            objectName: "searchResult"
            anchors.verticalCenter: parent.verticalCenter
            rightPadding: Metrics.searchBarSpacing
            color: bar.palette.windowText
            opacity: Metrics.mutedOpacity
            font.pointSize: Metrics.detailFontSize
            text: bar.result()
        }

        BarButton {
            tint: bar.palette.windowText
            objectName: "searchMatchCase"
            checked: bar.matchCase
            text: qsTr("Match case")
            hint: qsTr("Match case (Alt+C)")
            onClicked: bar.matchCaseToggled()

            Text {
                anchors.centerIn: parent
                color: bar.palette.windowText
                font.pointSize: Metrics.detailFontSize
                text: qsTr("Aa")
            }
        }

        BarButton {
            tint: bar.palette.windowText
            objectName: "searchPrevious"
            enabled: bar.count > 0
            text: qsTr("Previous match")
            icon.name: "go-up"
            hint: qsTr("Previous match (Shift+Enter)")
            onClicked: bar.previousRequested()
        }

        BarButton {
            tint: bar.palette.windowText
            objectName: "searchNext"
            enabled: bar.count > 0
            text: qsTr("Next match")
            icon.name: "go-down"
            hint: qsTr("Next match (Enter)")
            onClicked: bar.nextRequested()
        }

        BarButton {
            tint: bar.palette.windowText
            objectName: "searchClose"
            text: qsTr("Close the search")
            icon.name: "window-close"
            hint: qsTr("Close the search (Esc)")
            onClicked: bar.closeRequested()
        }
    }
}
