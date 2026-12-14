import QtQuick

Item {
    id: overview

    property url source
    property bool thumbnails: true
    property alias message: summary.message
    property alias messageIcon: summary.messageIcon
    readonly property bool finished: !fileDetails.exists || !overview.thumbnails || summary.finished

    function selectedText(): string {
        return summary.selectedText();
    }

    implicitWidth: summary.implicitWidth + Metrics.margin * 2
    implicitHeight: summary.implicitHeight + Metrics.margin * 2

    FileDetails {
        id: fileDetails

        source: overview.source
    }

    FileSummary {
        id: summary

        anchors.centerIn: parent
        source: fileDetails.exists ? fileDetails.source : ""
        thumbnails: overview.thumbnails
        iconName: fileDetails.iconName
        details: [fileDetails.typeName, fileDetails.size, fileDetails.modified === "" ? "" : qsTr("Modified %1").arg(fileDetails.modified)].filter(line => line !== "")
    }
}
