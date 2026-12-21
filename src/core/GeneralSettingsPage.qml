import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

WindowPage {
    id: page

    required property SettingsDraft draft
    required property DolphinShortcut spaceKey

    title: qsTr("General")
    iconName: "configure"
    settingsGroup: SettingsDraft.Group.General

    SpaceNotice {
        objectName: "spaceNotice"
        Layout.fillWidth: true
        Layout.bottomMargin: Kirigami.Units.largeSpacing
        shortcut: page.spaceKey
    }

    PageSection {
        label: qsTr("Space key")
        visible: page.spaceKey.known

        RowLayout {
            visible: page.spaceKey.notice === DolphinShortcut.Notice.None || page.spaceKey.notice === DolphinShortcut.Notice.Ready
            spacing: Kirigami.Units.smallSpacing

            Button {
                objectName: "changeSpace"
                enabled: !page.spaceKey.busy
                text: page.spaceKey.bound ? qsTr("Give Space back to Dolphin") : qsTr("Use Space for previews")
                onClicked: page.spaceKey.bound ? page.spaceKey.unbind() : page.spaceKey.bind()
            }

            Kirigami.ContextualHelpButton {
                toolTipText: page.spaceKey.bound ? qsTr("The Space key is saved in your personal Dolphin settings, so uninstalling Keek may not change it back. This button does: Space turns on selection mode again.") : qsTr("In Dolphin, Space normally turns on selection mode, for picking several files. This button changes only the Space key, and you can give it back here at any time.")
            }
        }

        SettingDescription {
            objectName: "spaceStatus"
            text: page.spaceKey.bound ? qsTr("Space previews files with Keek. Give it back before you uninstall Keek.") : qsTr("Space does not open previews in Dolphin.")
        }
    }

    PageSection {
        label: qsTr("Dolphin")

        CheckBox {
            id: selectInDolphin

            objectName: "selectInDolphin"
            text: qsTr("Select the last file shown")
            onToggled: page.draft.selectInDolphin = selectInDolphin.checked

            Binding on checked {
                value: page.draft.selectInDolphin
            }
        }

        SettingDescription {
            button: selectInDolphin
            text: qsTr("When you move to another file with the arrow keys and close the popup with Space or Esc, Dolphin selects that file, if a Dolphin window shows its folder.")
        }
    }

    PageSection {
        label: qsTr("When the popup closes")

        RowLayout {
            spacing: Kirigami.Units.smallSpacing

            CheckBox {
                id: stop

                objectName: "stop"
                text: qsTr("Stop Keek after")
                onToggled: page.draft.whenClosed = stop.checked ? GeneralSettings.WhenClosed.Stop : GeneralSettings.WhenClosed.KeepReady

                Binding on checked {
                    value: page.draft.whenClosed === GeneralSettings.WhenClosed.Stop
                }
            }

            SpinBox {
                id: stopAfterBox

                objectName: "stopAfter"
                from: 0
                to: GeneralSettings.maximumStopAfter
                editable: true
                live: true
                enabled: stop.checked
                onValueChanged: page.draft.stopAfter = stopAfterBox.value

                Binding on value {
                    value: page.draft.stopAfter
                }
            }

            ComboBox {
                id: unit

                objectName: "stopAfterUnit"
                model: [qsTr("seconds", "", stopAfterBox.value), qsTr("minutes", "", stopAfterBox.value)]
                enabled: stop.checked
                onActivated: page.draft.stopAfterUnit = unit.currentIndex === 0 ? GeneralSettings.Unit.Seconds : GeneralSettings.Unit.Minutes

                Binding on currentIndex {
                    value: page.draft.stopAfterUnit === GeneralSettings.Unit.Seconds ? 0 : 1
                }
            }

            Kirigami.ContextualHelpButton {
                toolTipText: qsTr("Once it has stopped, Keek uses no memory, and the next preview takes as long as the first one after login. With 0, Keek stops as soon as the popup closes.")
            }
        }

        SettingDescription {
            button: stop
            text: qsTr("When this is off, Keek stays ready and the next preview opens instantly.")
        }
    }
}
