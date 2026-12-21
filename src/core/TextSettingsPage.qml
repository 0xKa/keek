import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

WindowPage {
    id: page

    required property SettingsDraft draft

    title: qsTr("Text files")
    iconName: "format-justify-left"
    settingsGroup: SettingsDraft.Group.Text

    PageSection {
        label: qsTr("Line numbers")

        RowLayout {
            ComboBox {
                id: lineNumbers

                objectName: "lineNumbers"
                model: [qsTr("All text files"), qsTr("Code files only"), qsTr("Never")]
                onActivated: page.draft.lineNumbers = lineNumbers.currentIndex === 0 ? TextSettings.LineNumbers.All : lineNumbers.currentIndex === 1 ? TextSettings.LineNumbers.CodeOnly : TextSettings.LineNumbers.Never

                Binding on currentIndex {
                    value: page.draft.lineNumbers === TextSettings.LineNumbers.All ? 0 : page.draft.lineNumbers === TextSettings.LineNumbers.CodeOnly ? 1 : 2
                }
            }
        }

        SettingDescription {
            text: qsTr("Code files are the ones shown with syntax colours, such as source code, JSON, Markdown and logs.")
        }
    }

    PageSection {
        label: qsTr("Long lines")

        CheckBox {
            id: wrapLines

            objectName: "wrapLines"
            text: qsTr("Wrap to fit the popup")
            onToggled: page.draft.wrapLines = wrapLines.checked

            Binding on checked {
                value: page.draft.wrapLines
            }
        }

        SettingDescription {
            button: wrapLines
            text: qsTr("When this is off, long lines run past the edge. Scroll sideways with Shift + wheel or the touchpad.")
        }
    }
}
