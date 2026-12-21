import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: notice

    default property alias buttons: buttonRow.data
    required property string title
    required property string message
    required property string iconName
    required property color tone
    property string help

    implicitHeight: content.implicitHeight + Kirigami.Units.largeSpacing * 2
    radius: Kirigami.Units.cornerRadius
    color: Kirigami.ColorUtils.tintWithAlpha(palette.window, notice.tone, 0.15)
    border.color: notice.tone

    RowLayout {
        id: content

        anchors.fill: parent
        anchors.margins: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.largeSpacing

        Kirigami.Icon {
            Layout.preferredWidth: Kirigami.Units.iconSizes.smallMedium
            Layout.preferredHeight: Kirigami.Units.iconSizes.smallMedium
            Layout.alignment: Qt.AlignTop
            source: notice.iconName
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                Label {
                    objectName: "noticeTitle"
                    text: notice.title
                    font.bold: true
                }

                Kirigami.ContextualHelpButton {
                    visible: notice.help.length > 0
                    toolTipText: notice.help
                }

                Item {
                    Layout.fillWidth: true
                }
            }

            Label {
                Layout.fillWidth: true
                text: notice.message
                wrapMode: Text.WordWrap
            }

            RowLayout {
                id: buttonRow

                Layout.topMargin: Kirigami.Units.smallSpacing
                spacing: Kirigami.Units.smallSpacing
            }
        }
    }
}
