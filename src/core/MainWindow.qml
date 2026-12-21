pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Page {
    id: root

    readonly property list<WindowPage> pages: [generalPage, titleBarPage, textPage, mediaPage, keysPage, aboutPage]
    readonly property WindowPage currentPage: root.pages[sidebar.currentIndex]

    function showTitleBarSettings() {
        sidebar.currentIndex = root.pages.indexOf(titleBarPage);
    }

    SettingsDraft {
        id: settings

        group: root.currentPage.settingsGroup
    }

    DolphinShortcut {
        id: dolphinShortcut
    }

    Connections {
        target: root.Window.window

        function onActiveChanged() {
            dolphinShortcut.refresh();
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: Kirigami.Units.gridUnit * 10
            color: Kirigami.Theme.backgroundColor
            Kirigami.Theme.inherit: false
            Kirigami.Theme.colorSet: Kirigami.Theme.View

            ListView {
                id: sidebar

                objectName: "sidebar"
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: spaceStatus.top
                anchors.margins: Kirigami.Units.smallSpacing
                clip: true
                focus: true
                activeFocusOnTab: true
                boundsBehavior: Flickable.StopAtBounds
                model: root.pages

                delegate: Column {
                    id: entry

                    required property int index
                    required property WindowPage modelData
                    readonly property bool afterSettings: entry.modelData === keysPage

                    width: ListView.view.width

                    Kirigami.Separator {
                        visible: entry.afterSettings
                        width: entry.width
                    }

                    ItemDelegate {
                        objectName: entry.modelData.objectName + "Entry"
                        width: entry.width
                        text: entry.modelData.title
                        icon.name: entry.modelData.iconName
                        highlighted: entry.ListView.isCurrentItem
                        focusPolicy: Qt.NoFocus
                        onClicked: {
                            sidebar.currentIndex = entry.index;
                            sidebar.forceActiveFocus();
                        }
                    }
                }
            }

            SpaceStatus {
                id: spaceStatus

                objectName: "spaceInDolphin"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: Kirigami.Units.smallSpacing
                shortcut: dolphinShortcut
                onClicked: sidebar.currentIndex = root.pages.indexOf(generalPage)
            }
        }

        Kirigami.Separator {
            Layout.fillHeight: true
        }

        ColumnLayout {
            spacing: 0

            StackLayout {
                currentIndex: sidebar.currentIndex

                GeneralSettingsPage {
                    id: generalPage

                    objectName: "generalPage"
                    spaceKey: dolphinShortcut
                    draft: settings
                }

                TitleBarSettingsPage {
                    id: titleBarPage

                    objectName: "titleBarPage"
                    draft: settings
                }

                TextSettingsPage {
                    id: textPage

                    objectName: "textPage"
                    draft: settings
                }

                MediaSettingsPage {
                    id: mediaPage

                    objectName: "mediaPage"
                    draft: settings
                }

                KeysPage {
                    id: keysPage

                    objectName: "keysPage"
                }

                AboutPage {
                    id: aboutPage

                    objectName: "aboutPage"
                }
            }

            Kirigami.Separator {
                Layout.fillWidth: true
                visible: footer.visible
            }

            RowLayout {
                id: footer

                Layout.margins: Kirigami.Units.largeSpacing
                visible: root.currentPage.settingsGroup !== SettingsDraft.Group.None
                spacing: Kirigami.Units.smallSpacing

                Button {
                    objectName: "defaults"
                    text: qsTr("Defaults")
                    icon.name: "document-revert"
                    enabled: !settings.atDefaults
                    onClicked: settings.restoreDefaults()
                }

                Item {
                    Layout.fillWidth: true
                }

                Button {
                    objectName: "apply"
                    text: qsTr("Apply")
                    icon.name: "dialog-ok-apply"
                    enabled: settings.unapplied
                    onClicked: settings.apply()
                }
            }
        }
    }

    Shortcut {
        sequences: [StandardKey.Close]
        onActivated: root.Window.window.close()
    }
}
