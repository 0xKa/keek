import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

WindowPage {
    id: page

    required property SettingsDraft draft

    title: qsTr("Audio and video")
    iconName: "audio-volume-high"
    settingsGroup: SettingsDraft.Group.Media

    PageSection {
        label: qsTr("Sound")

        CheckBox {
            id: muteAudio

            objectName: "muteAudio"
            text: qsTr("Mute audio")
            onToggled: page.draft.audioMuted = muteAudio.checked

            Binding on checked {
                value: page.draft.audioMuted
            }
        }

        CheckBox {
            id: muteVideo

            objectName: "muteVideo"
            text: qsTr("Mute video")
            onToggled: page.draft.videoMuted = muteVideo.checked

            Binding on checked {
                value: page.draft.videoMuted
            }
        }

        SettingDescription {
            text: qsTr("Pressing M in the popup changes these too.")
        }
    }
}
