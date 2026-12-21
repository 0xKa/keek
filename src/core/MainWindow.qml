import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Page {
    id: root

    function showSettings() {
        tabs.currentIndex = 0;
    }

    header: TabBar {
        id: tabs

        TabButton {
            width: implicitWidth
            text: qsTr("Settings")
        }

        TabButton {
            objectName: "keysTab"
            width: implicitWidth
            text: qsTr("Keys")
        }
    }

    StackLayout {
        anchors.fill: parent
        currentIndex: tabs.currentIndex

        SettingsPage {}

        KeysPage {
            objectName: "keysPage"
        }
    }

    Shortcut {
        sequences: [StandardKey.Close]
        onActivated: root.Window.window.close()
    }
}
