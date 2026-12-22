pragma Singleton
import QtQuick

QtObject {
    id: metrics

    readonly property FontMetrics baseFont: FontMetrics {
        font: Application.font
    }
    readonly property real baseFontSize: Application.font.pointSize > 0 ? Application.font.pointSize : Application.font.pixelSize > 0 ? Application.font.pixelSize * 72 / 96 : 10

    readonly property int popupMinimumWidth: 480
    readonly property int popupMinimumHeight: 320
    readonly property int popupDefaultWidth: 960
    readonly property int popupDefaultHeight: 640
    readonly property int resizeEdgeSize: 6
    readonly property int resizeCornerSize: 16
    readonly property int textColumns: 100
    readonly property int vectorImageSize: 512
    readonly property int vectorImagePixels: 4096
    readonly property int revealDuration: 120
    readonly property int busyIndicatorDelay: 150
    readonly property int busyIndicatorSize: 48

    readonly property int margin: 24
    readonly property int titleHeight: Math.max(40, Math.ceil(metrics.baseFont.height * 2))
    readonly property real titleFontSize: metrics.baseFontSize * 1.05
    readonly property int titleSpacing: 12
    readonly property int titleButtonSize: Math.round(metrics.titleHeight * 0.8)
    readonly property int titleIconSize: 16
    readonly property int toolTipDelay: 700
    readonly property real messageFontSize: metrics.baseFontSize * 1.2
    readonly property int messageIconSize: 22
    readonly property int messageWidth: 420
    readonly property real mutedOpacity: 0.7
    readonly property real outlineOpacity: 0.12

    readonly property int iconSize: 128
    readonly property int thumbnailSize: 256
    readonly property int detailSpacing: 6
    readonly property real detailFontSize: metrics.baseFontSize

    readonly property int sectionSpacing: 20
    readonly property int folderEntries: 8
    readonly property int entryListWidth: 360
    readonly property int entryHeight: Math.max(28, Math.ceil(metrics.baseFont.height + metrics.entryPadding))
    readonly property int entryIconSize: 22
    readonly property int entryPadding: 8
    readonly property int entryChevronSize: 10
    readonly property int entryIndent: metrics.entryChevronSize + metrics.entryPadding
    readonly property real entryGuideOpacity: 0.25
    readonly property int cornerRadius: 6

    readonly property int textPaddingX: 16
    readonly property int textPaddingY: 12
    readonly property int lineNumberSpacing: 16
    readonly property real lineNumberOpacity: 0.42
    readonly property real wrapArrowOpacity: 0.3
    readonly property int tabWidthInCharacters: 4
    readonly property int linesPerScrollStep: 1
    readonly property int linesKeptOnPageScroll: 2
    readonly property int horizontalScrollColumns: 6
    readonly property int wheelLinePixels: 40
    readonly property real wheelAccelerationStep: 0.35
    readonly property real wheelMaximumMultiplier: 2.8
    readonly property int wheelAccelerationWindow: 180
    readonly property real touchpadScrollFactor: 2.2
    readonly property int touchpadFlickWindow: 80
    readonly property real touchpadMinimumFlickVelocity: 150
    readonly property real maximumFlickVelocity: 6000
    readonly property real flickDeceleration: 2200
    readonly property int wheelScrollDuration: 100
    readonly property int noticeHeight: Math.max(28, Math.ceil(metrics.baseFont.height + metrics.entryPadding))
    readonly property int selectionScrollInterval: 16
    readonly property int selectionScrollMaximumStep: 40

    readonly property int markdownPadding: 28
    readonly property int markdownColumns: 95
    readonly property int quoteIndent: 18
    readonly property int quoteBarWidth: 3
    readonly property int codePadding: 12
    readonly property real codeOpacity: 0.07
    readonly property real borderOpacity: 0.25

    readonly property int tableCellPaddingX: 10
    readonly property int tableCellPaddingY: 4
    readonly property int tableCellWidth: 400
    readonly property real tableLineOpacity: 0.12
    readonly property real tableHeaderOpacity: 0.06

    readonly property int searchBarHeight: metrics.titleHeight + 4
    readonly property int searchFieldHeight: metrics.titleButtonSize
    readonly property int searchFieldRadius: 5
    readonly property real searchFieldOutlineOpacity: 0.3
    readonly property int searchBarPadding: 10
    readonly property int searchBarSpacing: 10
    readonly property real placeholderOpacity: 0.5
    readonly property int passwordFieldWidth: 300
    readonly property real matchOpacity: 0.42
    readonly property int matchRadius: 2
    readonly property real matchRevealFraction: 0.33

    readonly property int controlBarHeight: 48
    readonly property int timeLabelWidth: 56
    readonly property int seekStepMs: 5000
    readonly property int firstFrameTimeoutMs: 3000

    readonly property int pageSpacing: 16
    readonly property real pdfFullScale: 96 / 72
    readonly property real pdfPagePixels: 32000000
    readonly property real pdfSelectionOpacity: 0.35

    readonly property real zoomStep: 1.25
    readonly property real zoomTolerance: 0.002
    readonly property int zoomSettleDelay: 120
    readonly property real imageMinimumZoom: 0.1
    readonly property real imageMaximumZoom: 32
    readonly property real vectorMaximumZoom: 8
    readonly property real pixelatedZoom: 4
    readonly property real doubleClickZoom: 2
    readonly property int panStep: 40
    readonly property real pdfMinimumZoom: 0.25
    readonly property real pdfMaximumZoom: 4
    readonly property real textZoomStep: 1.1
    readonly property real textZoomPrecision: 0.05
    readonly property real textMinimumZoom: 0.5
    readonly property real textMaximumZoom: 4

    readonly property int copyNoticeDuration: 1500
    readonly property int copyNoticeMargin: 16
    readonly property int copyNoticeMaximumWidth: 420
    readonly property int copyNoticePaddingX: 14
    readonly property int copyNoticePaddingY: 7
    readonly property int copyNoticeRadius: 10
    readonly property int copyNoticeLineSpacing: 2
    readonly property int copyNoticeIconSpacing: 8
    readonly property int copyIconSize: 16
    readonly property real checkStrokeWidth: 1.8
    readonly property real copyNoticeOutlineOpacity: 0.14

    readonly property int scrollBarWidth: 6
    readonly property int scrollBarMargin: metrics.resizeEdgeSize
    readonly property int scrollBarAreaSize: Math.max(metrics.resizeCornerSize, metrics.scrollBarWidth + metrics.scrollBarMargin * 2)
    readonly property int scrollBarMinimumLength: 24
    readonly property real scrollBarOpacity: 0.35
    readonly property real scrollBarActiveOpacity: 0.6
}
