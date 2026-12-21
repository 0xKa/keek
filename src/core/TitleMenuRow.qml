import QtQuick
import QtQuick.Controls

CheckBox {
    id: row

    required property Menu owner
    required property string name
    property string shortcut
    property bool usable: true

    signal chosen(bool shown)

    objectName: "menu-" + row.name
    focusPolicy: Qt.StrongFocus
    icon.width: Metrics.titleIconSize
    icon.height: Metrics.titleIconSize
    rightPadding: row.leftPadding + (hint.visible ? hint.implicitWidth + Metrics.titleSpacing : 0)
    Keys.onReturnPressed: row.click()
    Keys.onEnterPressed: row.click()
    onToggled: row.chosen(row.checked)
    onHoveredChanged: {
        for (let i = 0; i < row.owner.count; ++i) {
            if (row.hovered && row.owner.itemAt(i) === row) {
                row.owner.currentIndex = i;
            }
        }
    }

    Label {
        id: hint

        anchors.right: row.right
        anchors.rightMargin: row.leftPadding
        anchors.verticalCenter: row.verticalCenter
        visible: hint.text !== ""
        opacity: Metrics.mutedOpacity
        objectName: "hint"
        text: row.usable ? row.shortcut : qsTr("Not for this file")
    }
}
