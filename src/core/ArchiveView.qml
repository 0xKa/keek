pragma ComponentBehavior: Bound

import QtQuick

PreviewView {
    id: view

    function selectedText(): string {
        return summary.selectedText();
    }

    function countText(): string {
        const files = info.fileCount === 1 ? qsTr("1 file") : qsTr("%1 files").arg(info.fileCount);
        const folders = info.folderCount === 1 ? qsTr("1 folder") : qsTr("%1 folders").arg(info.folderCount);
        if (info.folderCount === 0) {
            return info.fileCount === 0 ? qsTr("Empty archive") : files;
        }
        return info.fileCount === 0 ? folders : qsTr("%1, %2").arg(files).arg(folders);
    }

    ready: !info.loading
    error: info.failed ? qsTr("This archive could not be opened. It may be damaged or protected by a password.") : ""
    preferredWidth: !info.loading && !info.failed ? layout.implicitWidth + Metrics.margin * 2 : 0
    preferredHeight: !info.loading && !info.failed ? layout.implicitHeight + Metrics.margin * 2 : 0

    ArchiveInfo {
        id: info

        source: view.source
        maximumEntries: Metrics.folderEntries
    }

    FileDetails {
        id: fileDetails

        source: view.source
    }

    Column {
        id: layout

        anchors.centerIn: parent
        spacing: Metrics.sectionSpacing
        visible: !info.loading && !info.failed

        FileSummary {
            id: summary

            anchors.horizontalCenter: parent.horizontalCenter
            thumbnails: false
            iconName: fileDetails.iconName
            details: [view.countText(), qsTr("%1, %2 unpacked").arg(fileDetails.size).arg(info.unpackedSize), qsTr("Modified %1").arg(fileDetails.modified)]
        }

        EntryList {
            anchors.horizontalCenter: parent.horizontalCenter
            selection: summary.selection
            entries: info.entries
            moreEntries: info.moreEntries
            parentName: info.root
        }
    }
}
