pragma ComponentBehavior: Bound

import QtQuick

PreviewView {
    id: view

    readonly property bool dark: palette.base.hslLightness < 0.5
    readonly property Flickable activeFlickable: file.chunked ? chunkList : flickable

    ready: file.ready
    error: file.error
    preferredWidth: Math.min(file.columns, Metrics.textColumns) * metrics.averageCharacterWidth + Metrics.textPaddingX + Metrics.margin
    preferredHeight: (file.chunked ? file.lineCount * metrics.lineSpacing + Metrics.textPaddingY * 2 : flickable.contentHeight) + (noticeBar.visible ? noticeBar.height : 0)

    Keys.onPressed: event => {
        event.accepted = scroller.handle(event);
    }

    KeyScroller {
        id: scroller

        flickable: view.activeFlickable
        lineStep: metrics.lineSpacing * Metrics.linesPerScrollStep
        pageOverlap: metrics.lineSpacing * Metrics.linesKeptOnPageScroll
    }

    TextFile {
        id: file

        source: view.source
        tabWidth: Metrics.tabWidthInCharacters
    }

    FontMetrics {
        id: metrics

        font: file.fixedFont
    }

    Rectangle {
        anchors.fill: parent
        color: view.palette.base
    }

    Flickable {
        id: flickable

        anchors.fill: parent
        anchors.bottomMargin: noticeBar.visible ? noticeBar.height : 0
        contentWidth: width
        contentHeight: text.height + Metrics.textPaddingY * 2
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        visible: !file.chunked

        TextEdit {
            id: text

            x: Metrics.textPaddingX
            y: Metrics.textPaddingY
            width: Math.ceil(flickable.width - Metrics.textPaddingX - Metrics.margin)
            font: file.fixedFont
            color: view.palette.text
            textFormat: TextEdit.PlainText
            wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
            tabStopDistance: metrics.averageCharacterWidth * Metrics.tabWidthInCharacters
            readOnly: true
            selectByMouse: false
            activeFocusOnPress: false
        }
    }

    ListView {
        id: chunkList

        anchors.fill: parent
        anchors.bottomMargin: noticeBar.visible ? noticeBar.height : 0
        topMargin: Metrics.textPaddingY
        bottomMargin: Metrics.textPaddingY
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        visible: file.chunked
        model: file.chunked ? file.chunkCount : 0

        delegate: Item {
            id: chunkItem

            required property int index

            width: chunkList.width
            height: chunkText.implicitHeight

            TextEdit {
                id: chunkText

                x: Metrics.textPaddingX
                width: Math.ceil(chunkList.width - Metrics.textPaddingX - Metrics.margin)
                font: file.fixedFont
                color: view.palette.text
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
                tabStopDistance: metrics.averageCharacterWidth * Metrics.tabWidthInCharacters
                readOnly: true
                selectByMouse: false
                activeFocusOnPress: false

                TextHighlighter {
                    document: chunkText.textDocument
                    textFile: file
                    dark: view.dark
                    chunkIndex: chunkItem.index
                }
            }
        }
    }

    ScrollMarker {
        flickable: view.activeFlickable
    }

    Rectangle {
        id: noticeBar

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Metrics.noticeHeight
        color: view.palette.window
        visible: file.truncated

        Text {
            anchors.centerIn: parent
            color: view.palette.windowText
            text: qsTr("Only the first part of this file is shown")
        }
    }

    TextHighlighter {
        document: text.textDocument
        textFile: file.chunked ? null : file
        dark: view.dark
    }
}
