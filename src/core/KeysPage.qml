import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

WindowPage {
    id: page

    required property DolphinShortcut spaceKey
    readonly property bool spaceIsOff: page.spaceKey.known && !page.spaceKey.bound

    signal generalRequested

    title: qsTr("Keys")
    iconName: "input-keyboard"

    component KeyRow: RowLayout {
        id: row

        required property string keys
        required property string action
        property bool fillsRow: true

        Layout.fillWidth: true
        spacing: Kirigami.Units.largeSpacing

        Label {
            Layout.preferredWidth: Kirigami.Units.gridUnit * 9
            Layout.alignment: Qt.AlignTop
            text: row.keys
            opacity: Metrics.mutedOpacity
            wrapMode: Text.WordWrap
        }

        Label {
            Layout.fillWidth: row.fillsRow
            text: row.action
            wrapMode: Text.WordWrap
        }
    }

    PageSection {
        label: qsTr("In Dolphin")

        KeyRow {
            objectName: "spaceOn"
            visible: !page.spaceIsOff
            keys: qsTr("Space")
            action: qsTr("Preview the selected files")
        }

        KeyRow {
            objectName: "spaceOff"
            visible: page.spaceIsOff
            fillsRow: false
            keys: qsTr("Space")
            action: qsTr("Not set up yet.")

            Kirigami.LinkButton {
                objectName: "setUpSpace"
                text: qsTr("Set up in General")
                onClicked: page.generalRequested()
            }

            Item {
                Layout.fillWidth: true
            }
        }
    }

    PageSection {
        label: qsTr("In the popup")

        KeyRow {
            keys: qsTr("↑ or ←")
            action: qsTr("Show the previous file")
        }

        KeyRow {
            keys: qsTr("↓ or →")
            action: qsTr("Show the next file")
        }

        KeyRow {
            keys: qsTr("Enter")
            action: qsTr("Open the file in its default application")
        }

        KeyRow {
            keys: qsTr("P")
            action: qsTr("Pin the popup so it stays open when you click elsewhere, or unpin it")
        }

        KeyRow {
            keys: qsTr("Ctrl+C")
            action: qsTr("Copy the selected text, or the file's path when nothing is selected")
        }

        KeyRow {
            keys: qsTr("Ctrl+Shift+C")
            action: qsTr("Copy the file's name")
        }

        KeyRow {
            keys: qsTr("Space or Esc")
            action: qsTr("Close the popup")
        }

        KeyRow {
            keys: qsTr("Middle click")
            action: qsTr("Close the popup")
        }

        KeyRow {
            keys: qsTr("Right click")
            action: qsTr("On the title bar, choose the buttons it shows")
        }
    }

    PageSection {
        label: qsTr("Zoom in images, PDFs, text and tables")

        KeyRow {
            keys: qsTr("Ctrl+wheel or pinch")
            action: qsTr("Zoom in or out around the pointer")
        }

        KeyRow {
            keys: qsTr("Ctrl++ or Ctrl+-")
            action: qsTr("Zoom in or out")
        }

        KeyRow {
            keys: qsTr("Ctrl+0")
            action: qsTr("Go back to the size the file opened at")
        }

        KeyRow {
            keys: qsTr("Ctrl+1")
            action: qsTr("Show the file at 100%")
        }

        KeyRow {
            keys: qsTr("Double click")
            action: qsTr("Show an image at 100%, or at 200% when it already is, and back")
        }

        KeyRow {
            keys: qsTr("Drag or Ctrl+arrows")
            action: qsTr("Move around a zoomed image")
        }
    }

    PageSection {
        label: qsTr("Text and PDF")

        KeyRow {
            keys: qsTr("Ctrl+↑ or Ctrl+↓")
            action: qsTr("Scroll one line")
        }

        KeyRow {
            keys: qsTr("Ctrl+F")
            action: qsTr("Search in a text file, a PDF or a table")
        }

        KeyRow {
            keys: qsTr("Enter or Shift+Enter")
            action: qsTr("While searching, go to the next or the previous match. F3 and Shift+F3 do the same")
        }

        KeyRow {
            keys: qsTr("Alt+C")
            action: qsTr("While searching, match upper and lower case")
        }

        KeyRow {
            keys: qsTr("Esc")
            action: qsTr("Close the search bar")
        }

        KeyRow {
            keys: qsTr("Page Up or Page Down")
            action: qsTr("Scroll one page")
        }

        KeyRow {
            keys: qsTr("Home or End")
            action: qsTr("Go to the top or the bottom")
        }

        KeyRow {
            keys: qsTr("Shift+wheel")
            action: qsTr("Scroll sideways in a zoomed image or PDF, in a wide table, or in a text file when line wrapping is off")
        }

        KeyRow {
            keys: qsTr("Drag")
            action: qsTr("Select text in a text file, a PDF, a file's details, the names in a folder or an archive, or an error message, or cells in a table. Double click selects a word or a cell, triple click a line or a row, Shift+click extends the selection")
        }

        KeyRow {
            keys: qsTr("Ctrl+A")
            action: qsTr("Select all the text in a text file or a PDF, or every cell in a table")
        }

        KeyRow {
            keys: qsTr("Ctrl+U")
            action: qsTr("Switch a Markdown file between formatted and source, or a CSV file between a table and text")
        }

        KeyRow {
            keys: qsTr("Alt+← or Alt+→")
            action: qsTr("Go back or forward after following a link to another Markdown file")
        }

        KeyRow {
            keys: qsTr("Enter")
            action: qsTr("Unlock a PDF once you have typed its password")
        }

        KeyRow {
            keys: qsTr("Ctrl+click")
            action: qsTr("Open a link in a text file or a PDF")
        }
    }

    PageSection {
        label: qsTr("Audio and video")

        KeyRow {
            keys: qsTr("K")
            action: qsTr("Play or pause. Works for animated images too")
        }

        KeyRow {
            keys: qsTr("M")
            action: qsTr("Mute or unmute")
        }

        KeyRow {
            keys: qsTr("Shift+← or Shift+→")
            action: qsTr("Go back or forward 5 seconds")
        }
    }

    PageSection {
        label: qsTr("In this window")

        KeyRow {
            keys: qsTr("Ctrl+W")
            action: qsTr("Close the window")
        }
    }
}
