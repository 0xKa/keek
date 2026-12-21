import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: section

    required property string label

    Layout.fillWidth: true
    Layout.bottomMargin: Kirigami.Units.largeSpacing
    spacing: Kirigami.Units.smallSpacing

    Label {
        Layout.fillWidth: true
        text: section.label
        font.bold: true
    }
}
