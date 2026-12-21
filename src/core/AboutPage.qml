import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

WindowPage {
    id: page

    readonly property string repository: "https://github.com/0xKa/keek"

    title: qsTr("About")
    iconName: "help-about"

    RowLayout {
        Layout.fillWidth: true
        spacing: Kirigami.Units.largeSpacing * 2

        Kirigami.Icon {
            Layout.preferredWidth: Kirigami.Units.iconSizes.huge
            Layout.preferredHeight: Kirigami.Units.iconSizes.huge
            source: Qt.resolvedUrl("keek.svg")
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Heading {
                Layout.fillWidth: true
                level: 2
                text: "Keek"
            }

            Kirigami.SelectableLabel {
                objectName: "version"
                Layout.fillWidth: true
                text: qsTr("Version %1").arg(Application.version)
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("Instant file previews for KDE's Dolphin.")
                wrapMode: Text.WordWrap
            }
        }
    }

    GridLayout {
        Layout.topMargin: Kirigami.Units.largeSpacing
        columns: 2
        columnSpacing: Kirigami.Units.largeSpacing * 2
        rowSpacing: Kirigami.Units.smallSpacing

        Label {
            text: qsTr("Author")
            opacity: Metrics.mutedOpacity
        }

        Label {
            text: "Reda Hilal"
        }

        Label {
            text: qsTr("Licence")
            opacity: Metrics.mutedOpacity
        }

        Kirigami.UrlButton {
            objectName: "licence"
            text: qsTr("GNU General Public License, version 3")
            url: "https://www.gnu.org/licenses/gpl-3.0.html"
        }

        Label {
            text: qsTr("Source code")
            opacity: Metrics.mutedOpacity
        }

        Kirigami.UrlButton {
            objectName: "source"
            text: "github.com/0xKa/keek"
            url: page.repository
        }

        Label {
            text: qsTr("What's new")
            opacity: Metrics.mutedOpacity
        }

        Kirigami.UrlButton {
            objectName: "releases"
            text: qsTr("Changes in each version")
            url: page.repository + "/releases"
        }

        Label {
            text: qsTr("Problems and ideas")
            opacity: Metrics.mutedOpacity
        }

        Kirigami.UrlButton {
            objectName: "issues"
            text: qsTr("Report a problem or suggest a feature")
            url: page.repository + "/issues"
        }
    }
}
