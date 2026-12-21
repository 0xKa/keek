import QtQuick
import QtQuick.Controls
import org.kde.kirigami as Kirigami

Item {
    id: page

    implicitWidth: form.implicitWidth + Kirigami.Units.largeSpacing * 4
    implicitHeight: Math.min(form.implicitHeight, Kirigami.Units.gridUnit * 24) + Kirigami.Units.largeSpacing * 4

    ScrollView {
        id: scroll

        anchors.fill: parent
        contentWidth: scroll.availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical.policy: ScrollBar.AlwaysOn

        Item {

            width: scroll.availableWidth
            implicitHeight: form.implicitHeight + Kirigami.Units.largeSpacing * 4

            Kirigami.FormLayout {
                id: form

                x: Kirigami.Units.largeSpacing * 2
                y: Kirigami.Units.largeSpacing * 2
                width: scroll.availableWidth - Kirigami.Units.largeSpacing * 4

                Item {
                    Kirigami.FormData.isSection: true
                    Kirigami.FormData.label: qsTr("In Dolphin")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Space")
                    text: qsTr("Preview the selected files")
                }

                Item {
                    Kirigami.FormData.isSection: true
                    Kirigami.FormData.label: qsTr("In the popup")
                }

                Label {
                    Kirigami.FormData.label: qsTr("↑ or ←")
                    text: qsTr("Show the previous file")
                }

                Label {
                    Kirigami.FormData.label: qsTr("↓ or →")
                    text: qsTr("Show the next file")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Enter")
                    text: qsTr("Open the file in its default application")
                }

                Label {
                    Kirigami.FormData.label: qsTr("P")
                    text: qsTr("Pin the popup so it stays open when you click elsewhere, or unpin it")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Ctrl+C")
                    text: qsTr("Copy the selected text, or the file's path when nothing is selected")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Ctrl+Shift+C")
                    text: qsTr("Copy the file's name")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Space or Esc")
                    text: qsTr("Close the popup")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Middle click")
                    text: qsTr("Close the popup")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Right click")
                    text: qsTr("On the title bar, choose the buttons it shows")
                }

                Item {
                    Kirigami.FormData.isSection: true
                    Kirigami.FormData.label: qsTr("Zoom in images, PDFs and text")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Ctrl+wheel or pinch")
                    text: qsTr("Zoom in or out around the pointer")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Ctrl++ or Ctrl+-")
                    text: qsTr("Zoom in or out")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Ctrl+0")
                    text: qsTr("Go back to the size the file opened at")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Ctrl+1")
                    text: qsTr("Show the file at 100%")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Double click")
                    text: qsTr("Show an image at 100%, or at 200% when it already is, and back")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Drag or Ctrl+arrows")
                    text: qsTr("Move around a zoomed image")
                }

                Item {
                    Kirigami.FormData.isSection: true
                    Kirigami.FormData.label: qsTr("Text and PDF")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Ctrl+↑ or Ctrl+↓")
                    text: qsTr("Scroll one line")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Ctrl+F")
                    text: qsTr("Search in a text file or a PDF")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Enter or Shift+Enter")
                    text: qsTr("While searching, go to the next or the previous match. F3 and Shift+F3 do the same")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Alt+C")
                    text: qsTr("While searching, match upper and lower case")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Esc")
                    text: qsTr("Close the search bar")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Page Up or Page Down")
                    text: qsTr("Scroll one page")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Home or End")
                    text: qsTr("Go to the top or the bottom")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Shift+wheel")
                    text: qsTr("Scroll sideways in a zoomed image or PDF, or in a text file when line wrapping is off")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Drag")
                    text: qsTr("Select text in a text file, a PDF, a file's details, the names in a folder or an archive, or an error message. Double click selects a word, triple click a line, Shift+click extends the selection")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Ctrl+A")
                    text: qsTr("Select all the text in a text file or a PDF")
                }

                Item {
                    Kirigami.FormData.isSection: true
                    Kirigami.FormData.label: qsTr("Audio and video")
                }

                Label {
                    Kirigami.FormData.label: qsTr("K")
                    text: qsTr("Play or pause")
                }

                Label {
                    Kirigami.FormData.label: qsTr("M")
                    text: qsTr("Mute or unmute")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Shift+← or Shift+→")
                    text: qsTr("Go back or forward 5 seconds")
                }

                Item {
                    Kirigami.FormData.isSection: true
                    Kirigami.FormData.label: qsTr("In this window")
                }

                Label {
                    Kirigami.FormData.label: qsTr("Ctrl+W")
                    text: qsTr("Close the window")
                }
            }
        }
    }
}
