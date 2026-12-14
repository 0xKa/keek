import QtQuick

PreviewView {
    id: view

    function selectedText(): string {
        return overview.selectedText();
    }

    ready: overview.finished
    error: view.fileError
    preferredWidth: overview.finished ? overview.implicitWidth : 0
    preferredHeight: overview.finished ? overview.implicitHeight : 0

    FileOverview {
        id: overview

        anchors.fill: parent
        source: view.fileError === "" ? view.source : ""
        message: view.notice
        messageIcon: "dialog-information"
    }
}
