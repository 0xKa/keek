import QtQuick
import QtQuick.Controls

ToolButton {
    id: button

    required property string name
    required property list<string> shownButtons
    readonly property int slot: button.shownButtons.indexOf(button.name)

    objectName: button.name
    x: Math.max(0, button.slot) * button.width
    width: Metrics.titleButtonSize
    height: Metrics.titleButtonSize
    visible: button.slot >= 0
    focusPolicy: Qt.NoFocus
    display: AbstractButton.IconOnly
    icon.name: TitleButtons.iconName(button.name)
    icon.width: Metrics.titleIconSize
    icon.height: Metrics.titleIconSize
    ToolTip.visible: button.hovered
    ToolTip.delay: Metrics.toolTipDelay
}
