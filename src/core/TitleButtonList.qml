pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Frame {
    id: list

    required property SettingsDraft settings
    readonly property real rowHeight: Kirigami.Units.gridUnit * 2

    function move(from: int, to: int) {
        const order = Array.from(list.settings.buttonOrder);
        order.splice(to, 0, order.splice(from, 1)[0]);
        list.settings.buttonOrder = order;
    }

    function sync() {
        const order = list.settings.buttonOrder;
        for (let to = 0; to < order.length; ++to) {
            let from = to;
            while (from < rows.count && rows.get(from).name !== order[to]) {
                ++from;
            }
            if (from === rows.count) {
                rows.insert(to, {
                    name: order[to]
                });
            } else if (from !== to) {
                rows.move(from, to, 1);
            }
        }
    }

    padding: Kirigami.Units.smallSpacing
    implicitWidth: Kirigami.Units.gridUnit * 16
    implicitHeight: rows.count * list.rowHeight + list.topPadding + list.bottomPadding
    Component.onCompleted: list.sync()

    ListModel {
        id: rows
    }

    Connections {
        target: list.settings

        function onButtonOrderChanged() {
            list.sync();
        }
    }

    contentItem: Column {
        move: Transition {
            NumberAnimation {
                property: "y"
                duration: Kirigami.Units.shortDuration
                easing.type: Easing.OutCubic
            }
        }

        Repeater {
            model: rows

            delegate: Item {
                id: slot

                required property int index
                required property string name
                property real dragStart: 0
                readonly property real dragY: Math.max(0, Math.min((rows.count - 1) * list.rowHeight, slot.dragStart + drag.activeTranslation.y))

                objectName: "titleButton-" + slot.name
                width: list.availableWidth
                height: list.rowHeight
                z: drag.active ? 1 : 0

                Rectangle {
                    id: row

                    y: drag.active ? slot.dragY - slot.y : 0
                    width: slot.width
                    height: slot.height
                    radius: Kirigami.Units.cornerRadius
                    color: drag.active ? Kirigami.Theme.alternateBackgroundColor : "transparent"

                    RowLayout {
                        anchors.fill: parent
                        spacing: Kirigami.Units.smallSpacing

                        Kirigami.Icon {
                            objectName: "drag"
                            Layout.preferredWidth: Kirigami.Units.iconSizes.smallMedium
                            Layout.preferredHeight: Kirigami.Units.iconSizes.smallMedium
                            source: "handle-sort"

                            HoverHandler {
                                cursorShape: drag.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                            }

                            DragHandler {
                                id: drag

                                target: null
                                xAxis.enabled: false
                                onActiveChanged: {
                                    if (drag.active) {
                                        slot.dragStart = slot.index * list.rowHeight;
                                    }
                                }
                                onActiveTranslationChanged: {
                                    if (!drag.active) {
                                        return;
                                    }
                                    const to = Math.round(slot.dragY / list.rowHeight);
                                    if (to !== slot.index) {
                                        list.move(slot.index, to);
                                    }
                                }
                            }
                        }

                        CheckBox {
                            id: shown

                            objectName: "shown"
                            Layout.fillWidth: true
                            text: TitleButtons.label(slot.name)
                            icon.name: TitleButtons.iconName(slot.name)
                            onToggled: list.settings.hiddenButtons = TitleButtons.hiddenWith(list.settings.hiddenButtons, slot.name, shown.checked)

                            Binding on checked {
                                value: !list.settings.hiddenButtons.includes(slot.name)
                            }
                        }

                        ToolButton {
                            id: moveUp

                            objectName: "up"
                            text: qsTr("Move %1 up").arg(TitleButtons.label(slot.name))
                            display: AbstractButton.IconOnly
                            icon.name: "go-up"
                            enabled: slot.index > 0
                            onClicked: {
                                list.move(slot.index, slot.index - 1);
                                if (!moveUp.enabled) {
                                    moveDown.forceActiveFocus();
                                }
                            }
                        }

                        ToolButton {
                            id: moveDown

                            objectName: "down"
                            text: qsTr("Move %1 down").arg(TitleButtons.label(slot.name))
                            display: AbstractButton.IconOnly
                            icon.name: "go-down"
                            enabled: slot.index < rows.count - 1
                            onClicked: {
                                list.move(slot.index, slot.index + 1);
                                if (!moveDown.enabled) {
                                    moveUp.forceActiveFocus();
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
