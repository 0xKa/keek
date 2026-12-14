import QtQuick

MediaView {
    id: view

    function selectedText(): string {
        return summary.selectedText();
    }

    video: false
    preferredWidth: summary.implicitWidth + Metrics.margin * 2
    preferredHeight: summary.implicitHeight + Metrics.margin * 2 + Metrics.controlBarHeight

    FileDetails {
        id: fileDetails

        source: view.source
    }

    FileSummary {
        id: summary

        anchors.centerIn: parent
        source: fileDetails.exists ? fileDetails.source : ""
        iconName: fileDetails.iconName
        details: [view.title || fileDetails.typeName, view.artist, view.album].filter(line => line !== "")
    }
}
