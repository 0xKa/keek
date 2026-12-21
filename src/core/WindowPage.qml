import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: page

    default property alias content: body.data
    required property string title
    required property string iconName
    property int settingsGroup: SettingsDraft.Group.None
    readonly property real margin: Kirigami.Units.largeSpacing * 2

    implicitWidth: Kirigami.Units.gridUnit * 28
    implicitHeight: Math.min(body.implicitHeight, Kirigami.Units.gridUnit * 20) + page.margin * 2

    ScrollView {
        id: scroll

        anchors.fill: parent
        contentWidth: scroll.availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical.policy: ScrollBar.AlwaysOn

        Item {
            width: scroll.availableWidth
            implicitHeight: body.implicitHeight + page.margin * 2

            ColumnLayout {
                id: body

                x: page.margin
                y: page.margin
                width: page.width - page.margin * 2 - Kirigami.Units.gridUnit
                spacing: Kirigami.Units.largeSpacing

                Kirigami.Heading {
                    Layout.fillWidth: true
                    text: page.title
                }
            }
        }
    }
}
