import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

RowLayout {
    id: status

    required property DolphinShortcut shortcut
    readonly property string text: status.shortcut.bound ? qsTr("On. Select a file in Dolphin and press Space.") : qsTr("Off. Space does not open previews in Dolphin.")

    spacing: Kirigami.Units.smallSpacing

    Rectangle {
        Layout.preferredWidth: Kirigami.Units.smallSpacing * 2
        Layout.preferredHeight: Kirigami.Units.smallSpacing * 2
        radius: width / 2
        color: status.shortcut.bound ? Kirigami.Theme.positiveTextColor : "transparent"
        border.color: status.shortcut.bound ? Kirigami.Theme.positiveTextColor : Kirigami.Theme.disabledTextColor
    }

    Label {
        Layout.fillWidth: true
        text: status.text
        opacity: Metrics.mutedOpacity
        wrapMode: Text.WordWrap
    }
}
