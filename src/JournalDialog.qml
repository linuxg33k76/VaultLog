import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: dialog
    title: editExisting ? qsTr("Customize Journal Icon") : qsTr("New Journal")
    modal: true
    anchors.centerIn: parent
    width: Math.min(440, parent ? parent.width - 32 : 440)
    height: Math.min(journalCol.implicitHeight + 90, parent ? parent.height - 32 : 480)

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool editExisting: false
    property string targetJournal: ""
    property string selectedIcon: "📓"

    readonly property var emojiOptions: [
        "📓", "📔", "📕", "📗", "📘", "📙", "✍️", "🌿",
        "🏔️", "✈️", "💼", "❤️", "🌟", "🔥", "🌙", "☀️",
        "🎨", "🎵", "🏋️", "🧠", "🙏", "🏡", "📷", "☕"
    ]

    function openCreate() {
        editExisting = false;
        targetJournal = "";
        selectedIcon = "📓";
        nameField.text = "";
        customEmojiField.text = "";
        open();
        nameField.forceActiveFocus();
    }

    function openEditIcon(journalName) {
        editExisting = true;
        targetJournal = journalName;
        selectedIcon = backend.journalIcons[journalName] || "📓";
        nameField.text = journalName;
        customEmojiField.text = "";
        open();
    }

    background: Rectangle {
        color: theme.surface
        border.color: theme.border
        border.width: 1
        radius: Math.max(theme.radius, 6)
    }

    contentItem: ScrollView {
        clip: true
        contentWidth: availableWidth

        ColumnLayout {
            id: journalCol
            width: parent.width
            spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Rectangle {
                width: 44
                height: 44
                radius: Math.max(theme.radius, 6)
                color: theme.surfaceElevated
                border.color: theme.accent
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: dialog.selectedIcon
                    font.pixelSize: 22
                }
            }

            TextField {
                id: nameField
                Layout.fillWidth: true
                enabled: !dialog.editExisting
                placeholderText: qsTr("Journal name (e.g. Travel, Gratitude)")
                onAccepted: {
                    if (!dialog.editExisting && text.trim().length > 0) {
                        if (backend.createJournal(text, dialog.selectedIcon))
                            dialog.close();
                    }
                }
            }
        }

        Label {
            text: qsTr("Choose an icon / emoticon:")
            color: theme.muted
            font.pixelSize: 12
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 8
            rowSpacing: 6
            columnSpacing: 6

            Repeater {
                model: dialog.emojiOptions
                delegate: Rectangle {
                    required property string modelData
                    Layout.preferredWidth: 42
                    Layout.preferredHeight: 38
                    radius: Math.min(6, Math.max(theme.radius, 3))
                    color: dialog.selectedIcon === modelData ? theme.accent : theme.surfaceElevated

                    Text {
                        anchors.centerIn: parent
                        text: modelData
                        font.pixelSize: 18
                    }

                    TapHandler { onTapped: dialog.selectedIcon = modelData }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Label {
                text: qsTr("Or custom:")
                color: theme.muted
                font.pixelSize: 12
            }

            TextField {
                id: customEmojiField
                Layout.fillWidth: true
                placeholderText: qsTr("Paste or type any emoji...")
                onTextChanged: {
                    if (text.trim().length > 0)
                        dialog.selectedIcon = text.trim();
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Button {
                text: qsTr("Cancel")
                onClicked: dialog.close()
            }
            Button {
                highlighted: true
                text: dialog.editExisting ? qsTr("Save Icon") : qsTr("Create Journal")
                enabled: dialog.editExisting || nameField.text.trim().length > 0
                onClicked: {
                    if (dialog.editExisting) {
                        if (backend.setJournalIcon(dialog.targetJournal, dialog.selectedIcon))
                            dialog.close();
                    } else {
                        if (backend.createJournal(nameField.text, dialog.selectedIcon))
                            dialog.close();
                    }
                }
            }
        }
        }
    }
}
