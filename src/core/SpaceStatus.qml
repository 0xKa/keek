import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ItemDelegate {
    id: status

    required property DolphinShortcut shortcut

    visible: status.shortcut.known
    text: status.shortcut.bound ? qsTr("Space in Dolphin: on") : qsTr("Space in Dolphin: off")

    contentItem: RowLayout {
        spacing: Kirigami.Units.smallSpacing

        Rectangle {
            objectName: "spaceDot"
            Layout.preferredWidth: Kirigami.Units.smallSpacing * 2
            Layout.preferredHeight: Kirigami.Units.smallSpacing * 2
            radius: width / 2
            color: status.shortcut.bound ? Kirigami.Theme.positiveTextColor : "transparent"
            border.color: status.shortcut.bound ? Kirigami.Theme.positiveTextColor : Kirigami.Theme.disabledTextColor
        }

        Label {
            Layout.fillWidth: true
            text: status.text
            font: Kirigami.Theme.smallFont
            opacity: Metrics.mutedOpacity
            elide: Text.ElideRight
        }
    }
}
