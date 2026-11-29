import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: page

    implicitWidth: column.implicitWidth + Kirigami.Units.largeSpacing * 4
    implicitHeight: column.implicitHeight + Kirigami.Units.largeSpacing * 4

    readonly property int wantedWhenClosed: stop.checked ? GeneralSettings.WhenClosed.Stop : GeneralSettings.WhenClosed.KeepReady
    readonly property int wantedUnit: unit.currentIndex === 0 ? GeneralSettings.Unit.Seconds : GeneralSettings.Unit.Minutes
    readonly property bool unapplied: page.wantedWhenClosed !== GeneralSettings.whenClosed || count.value !== GeneralSettings.stopAfter || page.wantedUnit !== GeneralSettings.stopAfterUnit || muteAudio.checked !== MediaSettings.audioMuted || muteVideo.checked !== MediaSettings.videoMuted

    function apply() {
        GeneralSettings.whenClosed = page.wantedWhenClosed;
        GeneralSettings.stopAfter = count.value;
        GeneralSettings.stopAfterUnit = page.wantedUnit;
        MediaSettings.audioMuted = muteAudio.checked;
        MediaSettings.videoMuted = muteVideo.checked;
    }

    ColumnLayout {
        id: column

        anchors.fill: parent
        anchors.margins: Kirigami.Units.largeSpacing * 2
        spacing: Kirigami.Units.largeSpacing

        Kirigami.FormLayout {
            Layout.fillWidth: true

            RowLayout {
                Kirigami.FormData.label: qsTr("When the popup closes:")
                Kirigami.FormData.buddyFor: stop
                spacing: Kirigami.Units.smallSpacing

                CheckBox {
                    id: stop

                    objectName: "stop"
                    text: qsTr("Stop Keek after")

                    Binding on checked {
                        value: GeneralSettings.whenClosed === GeneralSettings.WhenClosed.Stop
                    }
                }

                SpinBox {
                    id: count

                    objectName: "stopAfter"
                    from: 0
                    to: GeneralSettings.maximumStopAfter
                    editable: true
                    live: true
                    enabled: stop.checked

                    Binding on value {
                        value: GeneralSettings.stopAfter
                    }
                }

                ComboBox {
                    id: unit

                    objectName: "stopAfterUnit"
                    model: [qsTr("seconds", "", count.value), qsTr("minutes", "", count.value)]
                    enabled: stop.checked

                    Binding on currentIndex {
                        value: GeneralSettings.stopAfterUnit === GeneralSettings.Unit.Seconds ? 0 : 1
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
                id: muteAudio

                Kirigami.FormData.label: qsTr("Audio and video:")
                objectName: "muteAudio"
                text: qsTr("Mute audio")

                Binding on checked {
                    value: MediaSettings.audioMuted
                }
            }

            CheckBox {
                id: muteVideo

                objectName: "muteVideo"
                text: qsTr("Mute video")

                Binding on checked {
                    value: MediaSettings.videoMuted
                }
            }

            SettingDescription {
                text: qsTr("Pressing M in the popup changes these too.")
            }
        }

        Item {
            Layout.fillHeight: true
        }

        Button {
            objectName: "apply"
            Layout.alignment: Qt.AlignRight
            text: qsTr("Apply")
            icon.name: "dialog-ok-apply"
            enabled: page.unapplied
            onClicked: page.apply()
        }
    }
}
