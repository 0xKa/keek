import QtQuick
import QtQuick.Controls

Item {
    id: prompt

    required property url source
    required property string message
    required property bool rejected
    property bool shown: false

    signal submitted(password: string)
    signal copyRequested
    signal openRequested
    signal closeRequested

    function focusField() {
        field.forceActiveFocus();
    }

    function selectPassword() {
        field.selectAll();
    }

    function selectedText(): string {
        return overview.selectedText();
    }

    implicitWidth: Math.max(overview.implicitWidth, Metrics.passwordFieldWidth + Metrics.margin * 2)
    implicitHeight: overview.implicitHeight + frame.height + Metrics.margin
    onSourceChanged: {
        field.clear();
        prompt.shown = false;
    }

    Keys.onPressed: event => {
        event.accepted = field.text !== "" && (event.key === Qt.Key_Left || event.key === Qt.Key_Right);
    }

    FileOverview {
        id: overview

        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.round((prompt.height - prompt.implicitHeight) / 2)
        width: overview.implicitWidth
        height: overview.implicitHeight
        source: prompt.source
        thumbnails: false
        message: prompt.message
        messageIcon: prompt.rejected ? "dialog-warning" : "object-locked"
    }

    Rectangle {
        id: frame

        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: overview.bottom
        width: Metrics.passwordFieldWidth
        height: Metrics.searchFieldHeight
        radius: Metrics.searchFieldRadius
        color: prompt.palette.base
        border.width: 1
        border.color: field.activeFocus ? prompt.palette.highlight : Qt.alpha(prompt.palette.windowText, Metrics.searchFieldOutlineOpacity)

        TextInput {
            id: field

            objectName: "passwordField"
            anchors.left: parent.left
            anchors.right: showButton.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.leftMargin: Metrics.searchBarPadding
            verticalAlignment: TextInput.AlignVCenter
            clip: true
            selectByMouse: true
            echoMode: prompt.shown ? TextInput.Normal : TextInput.Password
            passwordMaskDelay: 0
            inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
            color: prompt.palette.text
            selectionColor: prompt.palette.highlight
            selectedTextColor: prompt.palette.highlightedText
            font.pointSize: Metrics.detailFontSize
            Accessible.role: Accessible.EditableText
            Accessible.name: placeholder.text
            Accessible.passwordEdit: true
            Keys.onPressed: event => {
                if (event.matches(StandardKey.Copy)) {
                    if (!event.isAutoRepeat) {
                        prompt.copyRequested();
                    }
                    event.accepted = true;
                    return;
                }
                const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
                const plain = (event.modifiers & ~Qt.KeypadModifier) === Qt.NoModifier;
                if (!plain || (!enter && (event.key !== Qt.Key_Space || field.text !== ""))) {
                    event.accepted = false;
                    return;
                }
                event.accepted = true;
                if (event.isAutoRepeat) {
                    return;
                }
                if (!enter) {
                    prompt.closeRequested();
                } else if (field.text === "") {
                    prompt.openRequested();
                } else {
                    prompt.submitted(field.text);
                }
            }
        }

        Text {
            id: placeholder

            anchors.fill: field
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            visible: field.text === "" && !field.inputMethodComposing
            color: prompt.palette.text
            opacity: Metrics.placeholderOpacity
            font.pointSize: Metrics.detailFontSize
            text: qsTr("Password")
        }

        MouseArea {
            anchors.fill: field
            acceptedButtons: Qt.NoButton
            cursorShape: Qt.IBeamCursor
        }

        ToolButton {
            id: showButton

            objectName: "showPassword"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: Metrics.searchFieldHeight
            height: Metrics.searchFieldHeight
            focusPolicy: Qt.NoFocus
            display: AbstractButton.IconOnly
            text: prompt.shown ? qsTr("Hide the password") : qsTr("Show the password")
            icon.name: prompt.shown ? "password-show-off" : "password-show-on"
            icon.width: Metrics.titleIconSize
            icon.height: Metrics.titleIconSize
            icon.color: prompt.palette.text
            ToolTip.visible: showButton.hovered
            ToolTip.delay: Metrics.toolTipDelay
            ToolTip.text: showButton.text
            onClicked: prompt.shown = !prompt.shown
        }
    }
}
