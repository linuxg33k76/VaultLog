import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: dialog
    title: editExisting ? qsTr("Edit Journal") : qsTr("New Journal")
    modal: true
    anchors.centerIn: parent
    width: Math.min(440, parent ? parent.width - 32 : 440)
    height: Math.min(journalCol.implicitHeight + 90, parent ? parent.height - 32 : 520)

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool editExisting: false
    property string targetJournal: ""
    property string selectedIcon: "📓"
    property string errorText: ""

    readonly property var emojiOptions: [
        "📓", "📔", "📕", "📗", "📘", "📙", "✍️", "🌿",
        "🏔️", "✈️", "💼", "❤️", "🌟", "🔥", "🌙", "☀️",
        "🎨", "🎵", "🏋️", "🧠", "🙏", "🏡", "📷", "☕"
    ]

    function openCreate() {
        editExisting = false;
        targetJournal = "";
        selectedIcon = "📓";
        errorText = "";
        nameField.text = "";
        customEmojiField.text = "";
        open();
        nameField.forceActiveFocus();
    }

    function openEdit(journalName) {
        editExisting = true;
        targetJournal = journalName;
        selectedIcon = backend.journalIcons[journalName] || "📓";
        errorText = "";
        nameField.text = journalName;
        customEmojiField.text = "";
        open();
        nameField.forceActiveFocus();
        nameField.selectAll();
    }

    function openEditIcon(journalName) {
        openEdit(journalName);
    }

    function submit() {
        var trimmedName = nameField.text.trim();
        if (trimmedName.length === 0) {
            errorText = qsTr("Journal name cannot be empty.");
            return;
        }
        errorText = "";
        if (editExisting) {
            if (backend.updateJournal(targetJournal, trimmedName, selectedIcon))
                close();
            else
                errorText = backend.statusMessage;
        } else {
            if (backend.createJournal(trimmedName, selectedIcon))
                close();
            else
                errorText = backend.statusMessage;
        }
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
            Layout.topMargin: 6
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
                placeholderText: qsTr("Journal name (e.g. Travel, Gratitude)")
                onTextEdited: dialog.errorText = ""
                onAccepted: dialog.submit()
            }
        }

        Label {
            Layout.fillWidth: true
            visible: dialog.editExisting
            text: qsTr("Renaming also renames the journal folder and updates its entries.")
            color: theme.muted
            font.pixelSize: 11
            wrapMode: Text.Wrap
        }

        Label {
            Layout.fillWidth: true
            visible: dialog.errorText !== ""
            text: dialog.errorText
            color: "#e06c75"
            font.pixelSize: 11
            wrapMode: Text.Wrap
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
                text: dialog.editExisting ? qsTr("Save Changes") : qsTr("Create Journal")
                enabled: nameField.text.trim().length > 0
                onClicked: dialog.submit()
            }
        }
        }
    }
}
