pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

Rectangle {
    id: root

    required property Controller controller
    property int frontIndex: 0
    readonly property PreviewSlot front: root.frontIndex === 0 ? slotA : slotB
    readonly property PreviewSlot back: root.frontIndex === 0 ? slotB : slotA
    readonly property PreviewView view: root.front.view
    readonly property bool switching: root.back.loaded && !root.leaving
    property bool leaving: false
    property bool waiting: false
    property real revealProgress: 0
    property bool resizing: false
    property size resizeTarget: Qt.size(0, 0)
    readonly property int resizeDuration: Metrics.revealDuration * DesktopSettings.animationFactor
    readonly property size layoutSize: root.resizing ? root.resizeTarget : Qt.size(root.width, root.height)
    readonly property bool contentReady: root.front.ready && root.revealProgress >= 1 && !root.switching && !root.resizing
    readonly property string contentError: root.switching ? "" : root.front.error
    property size availableSize: Qt.size(Metrics.popupDefaultWidth, Metrics.popupDefaultHeight)
    readonly property size contentAvailable: Qt.size(root.availableSize.width, root.availableSize.height - Metrics.titleHeight)
    readonly property bool failed: root.front.failed
    readonly property bool locked: root.failed && root.view !== null && root.view.locked
    readonly property bool hasPreference: root.front.hasPreference
    readonly property bool sized: root.front.sized
    property real keptZoom: 0
    readonly property bool zoomable: root.view !== null && root.view.zoomable && !root.failed
    readonly property int zoomPercent: root.zoomable ? Math.round(root.view.zoomLevel * 100) : 0
    readonly property bool animated: root.view !== null && root.view.animated && !root.failed
    readonly property bool animationPlaying: root.animated && root.view.animationPlaying
    readonly property int animationFrame: root.animated ? root.view.animationFrame : 0
    readonly property bool searchable: root.view !== null && root.view.searchable && !root.failed
    property bool searchOpen: false
    property string searchText
    property bool searchMatchCase: false
    property bool controlHeld: false
    readonly property bool searchShown: root.searchOpen && root.searchable
    readonly property real searchHeight: root.searchShown ? Metrics.searchBarHeight : 0
    readonly property int matchCount: root.searchShown ? root.view.matchCount : 0
    readonly property int matchIndex: root.searchShown ? root.view.matchIndex : -1
    readonly property bool searchRunning: root.searchShown && root.view.searchRunning
    readonly property size minimumSize: Qt.size(Metrics.popupMinimumWidth, Metrics.popupMinimumHeight)

    signal moveRequested
    signal resizeRequested(int edges)

    function reveal() {
        if (!root.sized || root.revealProgress >= 1 || revealAnimation.running) {
            return;
        }
        if (DesktopSettings.animationFactor <= 0 || root.failed) {
            root.revealProgress = 1;
            root.finishReveal();
            return;
        }
        revealAnimation.start();
    }

    function finishReveal() {
        if (root.leaving) {
            root.leaving = false;
            root.back.clear();
        }
    }

    function showPreview() {
        const controller = root.controller;
        const component = controller.rendererComponent;
        revealAnimation.stop();
        busyDelay.stop();
        root.waiting = false;
        if (!root.front.loaded) {
            root.leaving = false;
            root.back.clear();
            root.revealProgress = 0;
            root.front.load(controller.previewUrl, component, controller.fileError, controller.notice, root.keptZoom, controller.fragment, Qt.size(0, 0));
            Qt.callLater(root.reveal);
            return;
        }
        const previous = root.switching ? root.back : root.front;
        const switchingView = previous.loaded && previous.source === controller.previewUrl && ((previous.component === "MarkdownView" && component === "TextView") || (previous.component === "TextView" && component === "MarkdownView"));
        const heldSize = switchingView ? (previous.heldSize.width > 0 ? previous.heldSize : root.layoutSize) : Qt.size(0, 0);
        root.leaving = false;
        root.revealProgress = 1;
        root.back.load(controller.previewUrl, component, controller.fileError, controller.notice, root.keptZoom, controller.fragment, heldSize);
        busyDelay.restart();
        Qt.callLater(root.swap);
    }

    function swap() {
        if (!root.switching || !root.back.presentable) {
            return;
        }
        busyDelay.stop();
        root.waiting = false;
        root.frontIndex = 1 - root.frontIndex;
        if (root.failed) {
            root.revealProgress = 1;
            root.back.clear();
            return;
        }
        root.revealProgress = 0;
        root.leaving = true;
        root.back.freeze();
        Qt.callLater(root.reveal);
    }

    function clearAll() {
        revealAnimation.stop();
        busyDelay.stop();
        root.waiting = false;
        root.leaving = false;
        slotA.clear();
        slotB.clear();
        root.frontIndex = 0;
        root.revealProgress = 0;
        root.keptZoom = 0;
        root.controlHeld = false;
        root.closeSearch();
        searchBar.query = "";
        root.searchMatchCase = false;
    }

    function openSearch() {
        if (!root.searchable) {
            return;
        }
        const selected = root.view.matchIndex < 0 ? root.view.selectedText().replace(/[\r\n]+$/, "") : "";
        if (selected !== "" && !/[\r\n\u2029]/.test(selected)) {
            searchBar.query = selected;
        }
        root.searchOpen = true;
        root.searchText = searchBar.query;
        searchBar.focusField();
        searchBar.selectQuery();
    }

    function closeSearch() {
        root.searchOpen = false;
        root.searchText = "";
    }

    function searchFor(text: string, matchCase: bool) {
        if (!root.searchable) {
            return;
        }
        root.searchMatchCase = matchCase;
        searchBar.query = text;
        root.searchOpen = true;
        root.searchText = text;
    }

    function nextMatch() {
        if (root.searchShown) {
            root.view.nextMatch();
        }
    }

    function previousMatch() {
        if (root.searchShown) {
            root.view.previousMatch();
        }
    }

    function handleSearchKey(event: KeyEvent): bool {
        const modifiers = event.modifiers & ~Qt.KeypadModifier;
        if (event.key === Qt.Key_F && modifiers === Qt.ControlModifier) {
            if (!event.isAutoRepeat) {
                root.openSearch();
            }
            return true;
        }
        if (!root.searchShown) {
            return false;
        }
        if (event.key === Qt.Key_C && modifiers === Qt.AltModifier) {
            if (!event.isAutoRepeat) {
                root.searchMatchCase = !root.searchMatchCase;
            }
            return true;
        }
        if ((modifiers & ~Qt.ShiftModifier) !== Qt.NoModifier) {
            return false;
        }
        switch (event.key) {
        case Qt.Key_Escape:
            if (!event.isAutoRepeat) {
                root.closeSearch();
            }
            return true;
        case Qt.Key_Return:
        case Qt.Key_Enter:
        case Qt.Key_F3:
            if (modifiers === Qt.ShiftModifier) {
                root.previousMatch();
            } else {
                root.nextMatch();
            }
            return true;
        }
        return false;
    }

    function restoreFocus() {
        if (root.searchShown) {
            searchBar.focusField();
        } else if (root.locked && root.passwordItem !== null) {
            root.passwordItem.focusField();
        } else {
            root.forceActiveFocus();
        }
    }

    function unlock(password: string) {
        if (!root.locked || root.switching) {
            return;
        }
        root.view.unlock(password);
        if (root.locked) {
            root.passwordItem.selectPassword();
        }
    }

    onSearchShownChanged: root.restoreFocus()
    onLockedChanged: root.restoreFocus()

    function zoomBy(steps: real) {
        if (root.zoomable) {
            root.view.zoomBy(steps, root.view.zoomOrigin.x, root.view.zoomOrigin.y);
        }
    }

    function zoomTo(level: real) {
        if (root.zoomable) {
            root.view.zoomTo(level, root.view.zoomOrigin.x, root.view.zoomOrigin.y);
        }
    }

    function handleZoomKey(key: int): bool {
        switch (key) {
        case Qt.Key_Plus:
        case Qt.Key_Equal:
            root.zoomBy(1);
            return true;
        case Qt.Key_Minus:
        case Qt.Key_Underscore:
            root.zoomBy(-1);
            return true;
        case Qt.Key_0:
            root.zoomTo(0);
            return true;
        case Qt.Key_1:
            root.zoomTo(1);
            return true;
        }
        return false;
    }

    onSizedChanged: root.reveal()
    onFailedChanged: {
        if (root.failed) {
            revealAnimation.stop();
            root.revealProgress = 1;
            root.finishReveal();
        }
    }
    readonly property PasswordPrompt passwordItem: passwordPrompt.item as PasswordPrompt
    readonly property FileOverview overviewItem: errorOverview.item as FileOverview
    readonly property Item errorItem: root.locked ? root.passwordItem : root.overviewItem
    readonly property bool holdingSize: !root.failed && root.front.heldSize.width > 0 && root.front.heldSize.height > 0
    readonly property real wantedWidth: root.failed ? (root.errorItem !== null ? root.errorItem.implicitWidth : Metrics.popupDefaultWidth) : root.holdingSize ? root.front.heldSize.width : root.hasPreference && root.view !== null ? root.view.preferredWidth : Metrics.popupDefaultWidth
    readonly property real wantedHeight: root.holdingSize ? root.front.heldSize.height : (root.failed ? (root.errorItem !== null ? root.errorItem.implicitHeight : Metrics.popupDefaultHeight) : root.hasPreference && root.view !== null ? root.view.preferredHeight : Metrics.popupDefaultHeight) + Metrics.titleHeight
    readonly property size preferredSize: Qt.size(Math.ceil(Math.min(root.availableSize.width, Math.max(Metrics.popupMinimumWidth, root.wantedWidth))), Math.ceil(Math.min(root.availableSize.height, Math.max(Metrics.popupMinimumHeight, root.wantedHeight))))

    color: palette.window
    focus: true

    Keys.forwardTo: root.view ? [root.view] : []

    TapHandler {
        acceptedButtons: Qt.MiddleButton
        onTapped: root.controller.hide()
    }

    TapHandler {
        acceptedButtons: Qt.BackButton
        onTapped: root.controller.goBack()
    }

    TapHandler {
        acceptedButtons: Qt.ForwardButton
        onTapped: root.controller.goForward()
    }
    function selectedText(): string {
        if (root.failed) {
            if (root.passwordItem !== null) {
                return root.passwordItem.selectedText();
            }
            return root.overviewItem !== null ? root.overviewItem.selectedText() : "";
        }
        return root.view !== null ? root.view.selectedText() : "";
    }

    function copy(nameOnly: bool) {
        const selected = nameOnly ? "" : root.selectedText();
        if (selected !== "") {
            if (root.controller.copy(selected)) {
                copyNotice.show(qsTr("Text copied"), "", Text.ElideNone);
            }
        } else if (nameOnly) {
            if (root.controller.copy(root.controller.currentFileName)) {
                copyNotice.show(qsTr("Name copied"), root.controller.currentFileName, Text.ElideMiddle);
            }
        } else if (root.controller.copy(root.controller.currentFile)) {
            copyNotice.show(qsTr("Path copied"), root.controller.currentFileDisplayPath, Text.ElideLeft);
        }
    }

    Keys.onPressed: event => {
        if (event.key === Qt.Key_Control) {
            root.controlHeld = true;
            return;
        }
        if (root.handleSearchKey(event)) {
            event.accepted = true;
            return;
        }
        const modifiers = event.modifiers & ~Qt.KeypadModifier;
        if (event.key === Qt.Key_C && modifiers === (Qt.ControlModifier | Qt.ShiftModifier)) {
            if (!event.isAutoRepeat) {
                root.copy(true);
            }
            event.accepted = true;
            return;
        }
        if (event.matches(StandardKey.Copy)) {
            if (!event.isAutoRepeat) {
                root.copy(false);
            }
            event.accepted = true;
            return;
        }
        if (event.key === Qt.Key_U && modifiers === Qt.ControlModifier) {
            if (!event.isAutoRepeat && root.controller.canShowSource) {
                root.controller.showingSource = !root.controller.showingSource;
            }
            event.accepted = true;
            return;
        }
        if (modifiers === Qt.AltModifier && event.key === Qt.Key_Left) {
            if (!event.isAutoRepeat && root.controller.canGoBack) {
                root.controller.goBack();
            }
            event.accepted = true;
            return;
        }
        if (modifiers === Qt.AltModifier && event.key === Qt.Key_Right) {
            if (!event.isAutoRepeat && root.controller.canGoForward) {
                root.controller.goForward();
            }
            event.accepted = true;
            return;
        }
        if ((modifiers & ~Qt.ShiftModifier) === Qt.ControlModifier && root.handleZoomKey(event.key)) {
            event.accepted = true;
            return;
        }
        if (modifiers !== Qt.NoModifier) {
            return;
        }
        if (root.searchShown && event.key !== Qt.Key_Up && event.key !== Qt.Key_Down) {
            event.accepted = true;
            return;
        }
        switch (event.key) {
        case Qt.Key_Up:
        case Qt.Key_Left:
            root.controller.move(-1, event.isAutoRepeat);
            break;
        case Qt.Key_Down:
        case Qt.Key_Right:
            root.controller.move(1, event.isAutoRepeat);
            break;
        case Qt.Key_Space:
        case Qt.Key_Escape:
            if (!event.isAutoRepeat) {
                root.controller.hide();
            }
            break;
        case Qt.Key_Return:
        case Qt.Key_Enter:
            if (!event.isAutoRepeat) {
                root.controller.openCurrentFile();
            }
            break;
        case Qt.Key_P:
            if (!event.isAutoRepeat) {
                root.controller.pinned = !root.controller.pinned;
            }
            break;
        default:
            return;
        }
        event.accepted = true;
    }

    readonly property bool showsPosition: TitleBarSettings.showPosition && root.controller.count > 1
    readonly property real titleInset: Math.max(Metrics.resizeEdgeSize + titleButtons.width, root.showsPosition ? Metrics.resizeEdgeSize + Metrics.titleSpacing + widestPosition.advanceWidth : 0) + Metrics.titleSpacing
    readonly property bool copiesText: root.view !== null && root.view.copiesText && !root.failed
    readonly property list<string> unusableButtons: [root.searchable ? "" : "search", root.controller.canShowSource && !root.failed ? "" : "source", root.copiesText ? "" : "copy"].filter(name => name !== "")
    readonly property list<string> shownButtons: TitleBarSettings.buttonOrder.filter(name => !TitleBarSettings.hiddenButtons.includes(name) && !root.unusableButtons.includes(name))
    property bool textCopied: false

    TextMetrics {
        id: widestPosition

        font: position.font
        text: position.format(root.controller.count, root.controller.count)
    }

    Keys.onReleased: event => {
        if (event.key === Qt.Key_Control) {
            root.controlHeld = false;
            return;
        }
        if (event.isAutoRepeat || (event.modifiers & ~Qt.KeypadModifier) !== Qt.NoModifier) {
            return;
        }
        switch (event.key) {
        case Qt.Key_Up:
        case Qt.Key_Left:
        case Qt.Key_Down:
        case Qt.Key_Right:
            root.controller.settle();
            event.accepted = true;
            break;
        }
    }

    Item {
        id: titleBar

        objectName: "titleBar"
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: Metrics.titleHeight

        DragHandler {
            id: titleDrag

            target: null
            onActiveChanged: {
                if (titleDrag.active) {
                    root.moveRequested();
                }
            }
        }

        TapHandler {
            acceptedButtons: Qt.RightButton
            gesturePolicy: TapHandler.WithinBounds
            onTapped: eventPoint => {
                titleMenu.active = true;
                (titleMenu.item as TitleMenu).popup(titleBar, eventPoint.position.x, titleBar.height);
            }
        }

        Loader {
            id: titleMenu

            function close() {
                if (titleMenu.item !== null) {
                    (titleMenu.item as TitleMenu).close();
                    titleMenu.active = false;
                }
            }

            active: false
            sourceComponent: TitleMenu {
                unusableButtons: root.unusableButtons
                onConfigureRequested: root.controller.openTitleBarSettings()
            }
        }
    }

    Text {
        id: title

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: root.titleInset
        anchors.rightMargin: root.titleInset
        height: Metrics.titleHeight
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideMiddle
        color: root.palette.windowText
        font.pointSize: Metrics.titleFontSize
        text: root.controller.currentFileName
    }

    Text {
        id: position

        objectName: "position"
        function format(index: int, count: int): string {
            return qsTr("%1 / %2").arg(index).arg(count);
        }

        anchors.left: parent.left
        anchors.leftMargin: Metrics.resizeEdgeSize + Metrics.titleSpacing
        anchors.verticalCenter: title.verticalCenter
        visible: root.showsPosition
        color: root.palette.windowText
        opacity: Metrics.mutedOpacity
        font.pointSize: Metrics.titleFontSize
        text: format(root.controller.index + 1, root.controller.count)
    }

    Item {
        id: titleButtons

        anchors.right: parent.right
        anchors.rightMargin: Metrics.resizeEdgeSize
        anchors.verticalCenter: title.verticalCenter
        width: root.shownButtons.length * Metrics.titleButtonSize
        height: Metrics.titleButtonSize
        z: 5

        TitleButton {
            name: "search"
            shownButtons: root.shownButtons
            checked: root.searchShown
            text: qsTr("Search")
            icon.color: root.palette.windowText
            ToolTip.text: qsTr("Search (Ctrl+F)")
            onClicked: {
                if (root.searchShown) {
                    root.closeSearch();
                } else {
                    root.openSearch();
                }
            }
        }

        TitleButton {
            name: "source"
            shownButtons: root.shownButtons
            checked: root.controller.showingSource
            text: root.controller.showingSource ? qsTr("Formatted") : qsTr("Source")
            icon.color: root.palette.windowText
            ToolTip.text: root.controller.showingSource ? qsTr("Show it formatted (Ctrl+U)") : qsTr("Show the source (Ctrl+U)")
            onClicked: root.controller.showingSource = !root.controller.showingSource
        }

        TitleButton {
            id: copyButton

            name: "copy"
            shownButtons: root.shownButtons
            text: qsTr("Copy the text")
            icon.name: root.textCopied ? "checkmark" : TitleButtons.iconName("copy")
            icon.color: root.palette.windowText
            ToolTip.visible: copyButton.hovered && !root.textCopied
            ToolTip.text: qsTr("Copy the selection, or the whole file")
            onClicked: root.view.copyText()
        }

        TitleButton {
            name: "pin"
            shownButtons: root.shownButtons
            checked: root.controller.pinned
            text: root.controller.pinned ? qsTr("Unpin") : qsTr("Pin")
            icon.color: root.palette.windowText
            ToolTip.text: root.controller.pinned ? qsTr("Close when you click elsewhere (P)") : qsTr("Keep open when you click elsewhere (P)")
            onClicked: root.controller.pinned = !root.controller.pinned
        }

        TitleButton {
            name: "close"
            shownButtons: root.shownButtons
            text: qsTr("Close")
            icon.color: root.palette.windowText
            ToolTip.text: qsTr("Close (Esc)")
            onClicked: root.controller.hide()
        }
    }

    Item {
        id: content

        anchors.top: title.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: searchBar.top
        clip: true

        PreviewSlot {
            id: slotA

            x: Math.round((content.width - slotA.width) / 2)
            y: Math.round((content.height - slotA.height) / 2)
            width: slotA.frozen ? slotA.frozenSize.width : root.layoutSize.width
            height: slotA.frozen ? slotA.frozenSize.height : root.layoutSize.height - Metrics.titleHeight - root.searchHeight
            controller: root.controller
            available: root.contentAvailable
            current: root.frontIndex === 0
            controlHeld: root.controlHeld
            searching: root.searchOpen
            searchText: root.searchText
            searchMatchCase: root.searchMatchCase
            z: root.frontIndex === 0 ? 1 : 0
            opacity: root.frontIndex === 0 ? (root.failed ? 0 : root.revealProgress) : root.leaving ? 1 - root.revealProgress : 0
        }

        PreviewSlot {
            id: slotB

            x: Math.round((content.width - slotB.width) / 2)
            y: Math.round((content.height - slotB.height) / 2)
            width: slotB.frozen ? slotB.frozenSize.width : root.layoutSize.width
            height: slotB.frozen ? slotB.frozenSize.height : root.layoutSize.height - Metrics.titleHeight - root.searchHeight
            controller: root.controller
            available: root.contentAvailable
            current: root.frontIndex === 1
            controlHeld: root.controlHeld
            searching: root.searchOpen
            searchText: root.searchText
            searchMatchCase: root.searchMatchCase
            z: root.frontIndex === 1 ? 1 : 0
            opacity: root.frontIndex === 1 ? (root.failed ? 0 : root.revealProgress) : root.leaving ? 1 - root.revealProgress : 0
        }

        MouseArea {
            id: zoomArea

            anchors.fill: parent
            z: 2
            acceptedButtons: Qt.NoButton
            enabled: root.zoomable
            onWheel: wheel => {
                if ((wheel.modifiers & Qt.ControlModifier) === 0 || root.view === null) {
                    wheel.accepted = false;
                    return;
                }
                if (wheel.angleDelta.y !== 0) {
                    const point = zoomArea.mapToItem(root.view, wheel.x, wheel.y);
                    root.view.zoomBy(wheel.angleDelta.y / 120, point.x, point.y);
                }
            }
        }

        PinchHandler {
            id: pinch

            property real startZoom: 1

            target: null
            enabled: root.zoomable
            onActiveChanged: {
                if (pinch.active && root.view !== null) {
                    pinch.startZoom = root.view.exactZoom;
                }
            }
            onActiveScaleChanged: {
                if (pinch.active && root.view !== null) {
                    const point = content.mapToItem(root.view, pinch.centroid.position);
                    root.view.zoomTo(pinch.startZoom * pinch.activeScale, point.x, point.y);
                }
            }
        }
    }

    SearchBar {
        id: searchBar

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: root.searchHeight
        visible: root.searchShown
        count: root.matchCount
        current: root.matchIndex
        running: root.searchRunning
        matchCase: root.searchMatchCase
        onQueryEdited: query => root.searchText = query
        onKeyPressed: event => {
            if (event.matches(StandardKey.Copy) && searchBar.selectedQuery === "") {
                if (!event.isAutoRepeat) {
                    root.copy(false);
                }
                event.accepted = true;
                return;
            }
            event.accepted = root.handleSearchKey(event);
        }
        onMatchCaseToggled: root.searchMatchCase = !root.searchMatchCase
        onPreviousRequested: root.previousMatch()
        onNextRequested: root.nextMatch()
        onCloseRequested: root.closeSearch()
    }

    Timer {
        id: copiedTimer

        interval: Metrics.copyNoticeDuration
        onTriggered: root.textCopied = false
    }

    CopyNotice {
        id: copyNotice

        anchors.horizontalCenter: content.horizontalCenter
        anchors.bottom: content.bottom
        anchors.bottomMargin: Metrics.copyNoticeMargin
        maximumWidth: Math.min(Metrics.copyNoticeMaximumWidth, content.width - 2 * Metrics.copyNoticeMargin)
        z: 3
    }

    BusyIndicator {
        id: busy

        objectName: "busy"
        anchors.centerIn: content
        width: Metrics.busyIndicatorSize
        height: Metrics.busyIndicatorSize
        z: 2
        running: visible
        visible: root.switching && root.waiting
    }

    Timer {
        id: busyDelay

        interval: Metrics.busyIndicatorDelay
        onTriggered: root.waiting = true
    }

    Connections {
        target: root.controller

        function onPreviewChanged() {
            root.showPreview();
        }

        function onShowingChanged() {
            if (!root.controller.showing) {
                titleMenu.close();
                copyNotice.dismiss();
                copiedTimer.stop();
                root.textCopied = false;
                root.clearAll();
            }
        }
    }

    Connections {
        target: root.view

        function onCopyRequested(text: string, detail: string) {
            if (root.controller.copy(text)) {
                copyNotice.show(qsTr("Text copied"), detail, Text.ElideRight);
                root.textCopied = true;
                copiedTimer.restart();
            }
        }

        function onZoomRequested() {
            if (root.view.keepsZoom) {
                root.keptZoom = root.view.chosenZoom;
            }
            copyNotice.showPlain(qsTr("%1%").arg(Math.round(root.view.zoomLevel * 100)));
        }
    }

    Connections {
        target: root.back

        function onPresentableChanged() {
            if (root.back.presentable) {
                Qt.callLater(root.swap);
            }
        }
    }

    NumberAnimation {
        id: revealAnimation

        target: root
        property: "revealProgress"
        from: 0
        to: 1
        duration: Metrics.revealDuration * DesktopSettings.animationFactor
        easing.type: Easing.OutCubic
        onFinished: root.finishReveal()
    }

    Binding {
        target: root.Window.window
        property: "color"
        value: root.color
        when: root.Window.window !== null
    }

    Connections {
        target: root.Window.window

        function onActiveChanged() {
            if (root.Window.window !== null && !root.Window.window.active) {
                root.controlHeld = false;
            }
        }
    }

    Repeater {
        model: [Qt.TopEdge, Qt.BottomEdge, Qt.LeftEdge, Qt.RightEdge, Qt.TopEdge | Qt.LeftEdge, Qt.TopEdge | Qt.RightEdge, Qt.BottomEdge | Qt.LeftEdge, Qt.BottomEdge | Qt.RightEdge]

        delegate: Item {
            id: handle

            required property int modelData
            readonly property bool atLeft: (handle.modelData & Qt.LeftEdge) !== 0
            readonly property bool atRight: (handle.modelData & Qt.RightEdge) !== 0
            readonly property bool atTop: (handle.modelData & Qt.TopEdge) !== 0
            readonly property bool atBottom: (handle.modelData & Qt.BottomEdge) !== 0
            readonly property bool horizontal: handle.atLeft || handle.atRight
            readonly property bool vertical: handle.atTop || handle.atBottom

            objectName: "resize" + handle.modelData
            z: 4
            width: handle.horizontal ? (handle.vertical ? Metrics.resizeCornerSize : Metrics.resizeEdgeSize) : root.width - 2 * Metrics.resizeCornerSize
            height: handle.vertical ? (handle.horizontal ? Metrics.resizeCornerSize : Metrics.resizeEdgeSize) : root.height - 2 * Metrics.resizeCornerSize
            x: handle.atLeft ? 0 : handle.atRight ? root.width - handle.width : Metrics.resizeCornerSize
            y: handle.atTop ? 0 : handle.atBottom ? root.height - handle.height : Metrics.resizeCornerSize

            HoverHandler {
                cursorShape: !handle.horizontal ? Qt.SizeVerCursor : !handle.vertical ? Qt.SizeHorCursor : handle.atLeft === handle.atTop ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
            }

            DragHandler {
                id: edgeDrag

                target: null
                onActiveChanged: {
                    if (edgeDrag.active) {
                        root.resizeRequested(handle.modelData);
                    }
                }
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        z: 6
        color: "transparent"
        border.width: 1
        border.color: Qt.alpha(root.palette.windowText, Metrics.outlineOpacity)
    }

    Loader {
        id: errorOverview

        anchors.fill: content
        active: root.failed && !root.locked
        visible: errorOverview.active
        z: 1
        sourceComponent: FileOverview {
            source: root.failed ? root.front.source : ""
            thumbnails: false
            message: root.contentError
        }
    }

    Loader {
        id: passwordPrompt

        anchors.fill: content
        active: root.locked
        visible: passwordPrompt.active
        z: 1
        onLoaded: root.restoreFocus()
        sourceComponent: PasswordPrompt {
            source: root.front.source
            message: root.front.error
            rejected: root.view !== null && root.view.password !== ""
            onSubmitted: password => root.unlock(password)
            onCopyRequested: root.copy(false)
            onOpenRequested: root.controller.openCurrentFile()
            onCloseRequested: root.controller.hide()
        }
    }
}
