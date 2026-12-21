pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

Menu {
    id: titleMenu

    required property list<string> unusableButtons

    signal configureRequested

    objectName: "titleMenu"
    popupType: Popup.Item
    enter: null
    exit: null

    Instantiator {
        model: TitleBarSettings.buttonOrder

        delegate: TitleMenuRow {
            id: row

            required property string modelData

            owner: titleMenu
            name: row.modelData
            text: TitleButtons.label(row.name)
            icon.name: TitleButtons.iconName(row.name)
            shortcut: TitleButtons.shortcut(row.name)
            usable: !titleMenu.unusableButtons.includes(row.name)
            onChosen: shown => TitleBarSettings.setButtonShown(row.name, shown)

            Binding on checked {
                value: !TitleBarSettings.hiddenButtons.includes(row.name)
            }
        }

        onObjectAdded: (index, object) => titleMenu.insertItem(index, object as TitleMenuRow)
        onObjectRemoved: (index, object) => titleMenu.removeItem(object as TitleMenuRow)
    }

    MenuSeparator {}

    TitleMenuRow {
        owner: titleMenu
        name: "position"
        text: qsTr("File position")
        icon.name: "format-list-ordered"
        onChosen: shown => TitleBarSettings.showPosition = shown

        Binding on checked {
            value: TitleBarSettings.showPosition
        }
    }

    MenuSeparator {}

    MenuItem {
        objectName: "menu-configure"
        text: qsTr("Configure buttons…")
        icon.name: "configure"
        icon.width: Metrics.titleIconSize
        icon.height: Metrics.titleIconSize
        onTriggered: titleMenu.configureRequested()
    }
}
