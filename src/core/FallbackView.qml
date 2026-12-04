import QtQuick

PreviewView {
    id: view

    ready: overview.finished
    error: view.fileError
    preferredWidth: overview.implicitWidth
    preferredHeight: overview.implicitHeight

    FileOverview {
        id: overview

        anchors.fill: parent
        source: view.fileError === "" ? view.source : ""
        message: view.notice
        messageIcon: "dialog-information"
    }
}
