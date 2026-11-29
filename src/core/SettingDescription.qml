import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Label {
    id: description

    property CheckBox button: null

    Layout.fillWidth: true
    Layout.maximumWidth: Kirigami.Units.gridUnit * 24
    leftPadding: description.button ? description.button.indicator.width + description.button.spacing : 0
    wrapMode: Text.WordWrap
    opacity: Metrics.mutedOpacity
}
