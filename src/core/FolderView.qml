pragma ComponentBehavior: Bound

import QtQuick

PreviewView {
    id: view

    readonly property int hiddenEntries: info.fileCount + info.folderCount - info.entries.length

    function selectedText(): string {
        return summary.selectedText();
    }

    function countText(): string {
        const files = info.fileCount === 1 ? qsTr("1 file") : qsTr("%1 files").arg(info.fileCount);
        const folders = info.folderCount === 1 ? qsTr("1 folder") : qsTr("%1 folders").arg(info.folderCount);
        if (info.folderCount === 0) {
            return info.fileCount === 0 ? qsTr("Empty folder") : files;
        }
        return info.fileCount === 0 ? folders : qsTr("%1, %2").arg(files).arg(folders);
    }

    ready: !info.counting
    presentable: true
    preferredWidth: layout.implicitWidth + Metrics.margin * 2
    preferredHeight: layout.implicitHeight + Metrics.margin * 2

    FolderInfo {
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

        FileSummary {
            id: summary

            anchors.horizontalCenter: parent.horizontalCenter
            thumbnails: false
            iconName: fileDetails.iconName
            details: [view.countText(), info.counting ? qsTr("Counting… %1").arg(info.totalSize) : info.totalSize, qsTr("Modified %1").arg(fileDetails.modified)]
        }

        EntryList {
            anchors.horizontalCenter: parent.horizontalCenter
            selection: summary.selection
            entries: info.entries
            moreEntries: view.hiddenEntries
        }
    }
}
