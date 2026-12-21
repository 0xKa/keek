import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

WindowPage {
    id: page

    required property SettingsDraft draft

    title: qsTr("Title bar")
    iconName: "window"
    settingsGroup: SettingsDraft.Group.TitleBar

    PageSection {
        label: qsTr("Position")

        CheckBox {
            id: showPosition

            objectName: "showPosition"
            text: qsTr("Show the file's position, such as 21 / 32")
            onToggled: page.draft.showPosition = showPosition.checked

            Binding on checked {
                value: page.draft.showPosition
            }
        }
    }

    PageSection {
        label: qsTr("Buttons")

        TitleButtonList {
            objectName: "titleButtonList"
            settings: page.draft
        }

        SettingDescription {
            text: qsTr("Hiding a button does not turn off its shortcut. Search, Source and Copy show only for files that support them. You can also right-click the popup's title bar.")
        }
    }
}
