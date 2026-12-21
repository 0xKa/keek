import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: page

    implicitWidth: form.implicitWidth + Kirigami.Units.largeSpacing * 4
    implicitHeight: Math.min(form.implicitHeight, Kirigami.Units.gridUnit * 28) + footer.implicitHeight + Kirigami.Units.largeSpacing * 5

    SettingsDraft {
        id: draft
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        ScrollView {
            id: scroll

            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: scroll.availableWidth
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ScrollBar.vertical.policy: ScrollBar.AlwaysOn

            Item {

                width: scroll.availableWidth
                implicitHeight: form.implicitHeight + Kirigami.Units.largeSpacing * 3

                Kirigami.FormLayout {
                    id: form

                    x: Kirigami.Units.largeSpacing * 2
                    y: Kirigami.Units.largeSpacing * 2
                    width: scroll.availableWidth - Kirigami.Units.largeSpacing * 4

                    RowLayout {
                        Kirigami.FormData.label: qsTr("When the popup closes:")
                        Kirigami.FormData.buddyFor: stop
                        spacing: Kirigami.Units.smallSpacing

                        CheckBox {
                            id: stop

                            objectName: "stop"
                            text: qsTr("Stop Keek after")
                            onToggled: draft.whenClosed = stop.checked ? GeneralSettings.WhenClosed.Stop : GeneralSettings.WhenClosed.KeepReady

                            Binding on checked {
                                value: draft.whenClosed === GeneralSettings.WhenClosed.Stop
                            }
                        }

                        SpinBox {
                            id: stopAfterBox

                            objectName: "stopAfter"
                            from: 0
                            to: GeneralSettings.maximumStopAfter
                            editable: true
                            live: true
                            enabled: stop.checked
                            onValueChanged: draft.stopAfter = stopAfterBox.value

                            Binding on value {
                                value: draft.stopAfter
                            }
                        }

                        ComboBox {
                            id: unit

                            objectName: "stopAfterUnit"
                            model: [qsTr("seconds", "", stopAfterBox.value), qsTr("minutes", "", stopAfterBox.value)]
                            enabled: stop.checked
                            onActivated: draft.stopAfterUnit = unit.currentIndex === 0 ? GeneralSettings.Unit.Seconds : GeneralSettings.Unit.Minutes

                            Binding on currentIndex {
                                value: draft.stopAfterUnit === GeneralSettings.Unit.Seconds ? 0 : 1
                            }
                        }
                    }

                    SettingDescription {
                        button: stop
                        text: qsTr("When this is off, Keek stays ready and the next preview opens instantly. When it is on, Keek uses no memory once it has stopped, and the next preview takes as long as the first one after login. With 0, Keek stops as soon as the popup closes.")
                    }

                    Item {
                        Kirigami.FormData.isSection: true
                    }

                    CheckBox {
                        id: selectInDolphin

                        Kirigami.FormData.label: qsTr("Dolphin:")
                        objectName: "selectInDolphin"
                        text: qsTr("Select the last file shown")
                        onToggled: draft.selectInDolphin = selectInDolphin.checked

                        Binding on checked {
                            value: draft.selectInDolphin
                        }
                    }

                    SettingDescription {
                        button: selectInDolphin
                        text: qsTr("When you move to another file with the arrow keys and close the popup with Space or Esc, Dolphin selects that file, if a Dolphin window shows its folder.")
                    }

                    Item {
                        Kirigami.FormData.isSection: true
                    }

                    CheckBox {
                        id: showPosition

                        Kirigami.FormData.label: qsTr("Title bar:")
                        objectName: "showPosition"
                        text: qsTr("Show the file's position, such as 21 / 32")
                        onToggled: draft.showPosition = showPosition.checked

                        Binding on checked {
                            value: draft.showPosition
                        }
                    }

                    TitleButtonList {
                        objectName: "titleButtonList"
                        settings: draft
                    }

                    SettingDescription {
                        text: qsTr("Hiding a button does not turn off its shortcut. Search and Copy show only for files that support them. You can also right-click the popup's title bar.")
                    }

                    Item {
                        Kirigami.FormData.isSection: true
                    }

                    RowLayout {
                        Kirigami.FormData.label: qsTr("Line numbers:")
                        Kirigami.FormData.buddyFor: lineNumbers

                        ComboBox {
                            id: lineNumbers

                            objectName: "lineNumbers"
                            model: [qsTr("All text files"), qsTr("Code files only"), qsTr("Never")]
                            onActivated: draft.lineNumbers = lineNumbers.currentIndex === 0 ? TextSettings.LineNumbers.All : lineNumbers.currentIndex === 1 ? TextSettings.LineNumbers.CodeOnly : TextSettings.LineNumbers.Never

                            Binding on currentIndex {
                                value: draft.lineNumbers === TextSettings.LineNumbers.All ? 0 : draft.lineNumbers === TextSettings.LineNumbers.CodeOnly ? 1 : 2
                            }
                        }
                    }

                    SettingDescription {
                        text: qsTr("Code files are the ones shown with syntax colours, such as source code, JSON, Markdown and logs.")
                    }

                    Item {
                        Kirigami.FormData.isSection: true
                    }

                    CheckBox {
                        id: wrapLines

                        Kirigami.FormData.label: qsTr("Long lines:")
                        objectName: "wrapLines"
                        text: qsTr("Wrap to fit the popup")
                        onToggled: draft.wrapLines = wrapLines.checked

                        Binding on checked {
                            value: draft.wrapLines
                        }
                    }

                    SettingDescription {
                        button: wrapLines
                        text: qsTr("When this is off, long lines run past the edge. Scroll sideways with Shift + wheel or the touchpad.")
                    }

                    Item {
                        Kirigami.FormData.isSection: true
                    }

                    CheckBox {
                        id: muteAudio

                        Kirigami.FormData.label: qsTr("Audio and video:")
                        objectName: "muteAudio"
                        text: qsTr("Mute audio")
                        onToggled: draft.audioMuted = muteAudio.checked

                        Binding on checked {
                            value: draft.audioMuted
                        }
                    }

                    CheckBox {
                        id: muteVideo

                        objectName: "muteVideo"
                        text: qsTr("Mute video")
                        onToggled: draft.videoMuted = muteVideo.checked

                        Binding on checked {
                            value: draft.videoMuted
                        }
                    }

                    SettingDescription {
                        text: qsTr("Pressing M in the popup changes these too.")
                    }
                }
            }
        }

        RowLayout {
            id: footer

            Layout.fillWidth: true
            Layout.leftMargin: Kirigami.Units.largeSpacing * 2
            Layout.rightMargin: Kirigami.Units.largeSpacing * 2
            Layout.bottomMargin: Kirigami.Units.largeSpacing * 2
            spacing: Kirigami.Units.smallSpacing

            Button {
                objectName: "defaults"
                text: qsTr("Defaults")
                icon.name: "document-revert"
                enabled: !draft.atDefaults
                onClicked: draft.restoreDefaults()
            }

            Item {
                Layout.fillWidth: true
            }

            Button {
                objectName: "apply"
                text: qsTr("Apply")
                icon.name: "dialog-ok-apply"
                enabled: draft.unapplied
                onClicked: draft.apply()
            }
        }
    }
}
