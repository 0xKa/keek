import QtQuick
import QtQuick.Controls
import org.kde.kirigami as Kirigami

Notice {
    id: notice

    required property DolphinShortcut shortcut
    readonly property bool offering: notice.shortcut.notice === DolphinShortcut.Notice.Offer
    readonly property bool ready: notice.shortcut.notice === DolphinShortcut.Notice.Ready

    visible: notice.shortcut.notice !== DolphinShortcut.Notice.None
    title: {
        switch (notice.shortcut.notice) {
        case DolphinShortcut.Notice.DolphinOpen:
            return qsTr("Close Dolphin first");
        case DolphinShortcut.Notice.Ready:
            return qsTr("Space is ready");
        case DolphinShortcut.Notice.Failed:
            return qsTr("Space could not be changed");
        }
        return qsTr("Use Space to preview files?");
    }
    message: {
        switch (notice.shortcut.notice) {
        case DolphinShortcut.Notice.DolphinOpen:
            return qsTr("Close every Dolphin window, then try again. An open Dolphin window can undo this change.");
        case DolphinShortcut.Notice.Ready:
            return qsTr("Open Dolphin, select a file and press Space.");
        case DolphinShortcut.Notice.Failed:
            return qsTr("Keek could not edit Dolphin's keyboard shortcuts. You can change them yourself in Dolphin, under Configure Keyboard Shortcuts.");
        }
        return qsTr("In Dolphin, Space normally turns on selection mode, for picking several files. Keek needs your OK to use it for previews instead.");
    }
    help: notice.offering ? qsTr("Dolphin keeps its keyboard shortcuts in your personal settings, so installing Keek does not change them. This button changes only the Space key. You can still open selection mode from Dolphin's menu (\"Select Files and Folders\"), and you can give Space back at any time on this page.") : ""
    iconName: notice.offering ? "dialog-information" : notice.ready ? "dialog-positive" : "dialog-warning"
    tone: notice.offering ? Kirigami.Theme.activeTextColor : notice.ready ? Kirigami.Theme.positiveTextColor : Kirigami.Theme.neutralTextColor

    Button {
        objectName: "useSpace"
        visible: notice.offering
        enabled: !notice.shortcut.busy
        text: qsTr("Use Space for previews")
        onClicked: notice.shortcut.bind()
    }

    Button {
        objectName: "retrySpace"
        visible: !notice.offering && !notice.ready
        enabled: !notice.shortcut.busy
        text: qsTr("Try again")
        onClicked: notice.shortcut.retry()
    }

    Button {
        objectName: "dismissSpace"
        text: notice.ready ? qsTr("Close") : qsTr("Not now")
        onClicked: notice.shortcut.dismiss()
    }
}
