pragma ComponentBehavior: Bound

import QtQuick

PreviewView {
    id: view

    function countText(): string {
        const files = info.fileCount === 1 ? qsTr("1 file") : qsTr("%1 files").arg(info.fileCount);
        const folders = info.folderCount === 1 ? qsTr("1 folder") : qsTr("%1 folders").arg(info.folderCount);
        if (info.folderCount === 0) {
            return info.fileCount === 0 ? qsTr("Empty archive") : files;
        }
        return info.fileCount === 0 ? folders : qsTr("%1, %2").arg(files).arg(folders);
    }

    function detailLines(): list<string> {
        const lines = [view.countText(), qsTr("%1, %2 unpacked").arg(details.size).arg(info.unpackedSize)];
        if (info.root !== "") {
            lines.push(qsTr("Everything is in %1").arg(info.root));
        }
        lines.push(qsTr("Modified %1").arg(details.modified));
        return lines;
    }

    ready: !info.loading
    error: info.failed ? qsTr("This archive could not be opened. It may be damaged or protected by a password.") : ""
    preferredWidth: layout.implicitWidth + Metrics.margin * 2
    preferredHeight: layout.implicitHeight + Metrics.margin * 2

    ArchiveInfo {
        id: info

        source: view.controller ? view.controller.currentFileUrl : ""
        maximumEntries: Metrics.folderEntries
    }

    FileDetails {
        id: details

        source: view.controller ? view.controller.currentFileUrl : ""
    }

    Column {
        id: layout

        anchors.centerIn: parent
        spacing: Metrics.sectionSpacing
        visible: !info.loading && !info.failed

        FileSummary {
            anchors.horizontalCenter: parent.horizontalCenter
            thumbnails: false
            iconName: details.iconName
            details: view.detailLines()
        }

        EntryList {
            anchors.horizontalCenter: parent.horizontalCenter
            entries: info.entries
            moreEntries: info.moreEntries
        }
    }
}
