import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "EmojiCatalog.js" as EmojiCatalog

Dialog {
    id: dialog
    title: editExisting ? qsTr("Edit Journal") : qsTr("New Journal")
    modal: true
    anchors.centerIn: parent
    width: Math.min(440, parent ? parent.width - 32 : 440)
    height: Math.min(journalCol.implicitHeight + 76, parent ? parent.height - 32 : 560)
    padding: 16
    header: UiDialogHeader { title: dialog.title }

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool editExisting: false
    property string targetJournal: ""
    property string selectedIcon: "📓"
    property string errorText: ""
    property string emojiQuery: ""

    readonly property var filteredEmojis: EmojiCatalog.search(emojiQuery)

    function openCreate() {
        editExisting = false;
        targetJournal = "";
        selectedIcon = "📓";
        errorText = "";
        emojiQuery = "";
        nameField.text = "";
        emojiSearchField.text = "";
        customEmojiField.text = "";
        open();
        nameField.forceActiveFocus();
    }

    function openEdit(journalName) {
        editExisting = true;
        targetJournal = journalName;
        selectedIcon = backend.journalIcons[journalName] || "📓";
        errorText = "";
        emojiQuery = "";
        nameField.text = journalName;
        emojiSearchField.text = "";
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
        border.color: theme.leatherEnabled ? theme.leatherEdge : theme.border
        border.width: 1
        radius: theme.leatherEnabled ? 6 : Math.max(theme.radius, 12)
    }

    contentItem: ScrollView {
        clip: true
        contentWidth: availableWidth

        ColumnLayout {
            id: journalCol
            width: parent.width
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                spacing: 10

                Rectangle {
                    Layout.preferredWidth: 40
                    Layout.preferredHeight: 40
                    radius: theme.leatherEnabled ? 5 : Math.max(theme.radius, 10)
                    color: theme.surfaceElevated
                    border.color: theme.accent
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: dialog.selectedIcon
                        font.pixelSize: 20
                    }
                }

                UiTextField {
                    id: nameField
                    Layout.fillWidth: true
                    placeholderText: qsTr("Journal name (e.g. Travel, Field Log)")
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
                color: theme.danger
                font.pixelSize: 11
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Label {
                    Layout.fillWidth: true
                    text: theme.leatherEnabled ? qsTr("[ CHOOSE ICON ]") : qsTr("Choose an icon / emoticon:")
                    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                    font.letterSpacing: theme.leatherEnabled ? 0.7 : 0
                    color: theme.leatherEnabled ? theme.brass : theme.muted
                    font.pixelSize: theme.leatherEnabled ? 10 : 11
                    font.bold: theme.leatherEnabled
                }

                Label {
                    text: dialog.emojiQuery.trim().length > 0
                          ? qsTr("%1 match(es)").arg(dialog.filteredEmojis.length)
                          : qsTr("%1 icons").arg(dialog.filteredEmojis.length)
                    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                    color: theme.muted
                    font.pixelSize: 10
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                UiTextField {
                    id: emojiSearchField
                    Layout.fillWidth: true
                    implicitHeight: 29
                    font.pixelSize: 11
                    placeholderText: qsTr("Search icons (e.g. fire, vault, travel, dog, coffee)...")
                    onTextChanged: dialog.emojiQuery = text
                }

                UiButton {
                    visible: emojiSearchField.text.length > 0
                    implicitWidth: 29
                    implicitHeight: 29
                    leftPadding: 0
                    rightPadding: 0
                    flat: true
                    text: "×"
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Clear search")
                    onClicked: {
                        emojiSearchField.text = "";
                        emojiSearchField.forceActiveFocus();
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 162
                radius: theme.leatherEnabled ? 5 : Math.max(theme.radius, 8)
                color: theme.isDark ? Qt.darker(theme.surfaceElevated, 1.15) : theme.background
                border.color: theme.leatherEnabled ? theme.leatherEdge : theme.border
                border.width: 1
                clip: true

                GridView {
                    id: emojiGrid
                    anchors.fill: parent
                    anchors.margins: 6
                    cellWidth: Math.floor(width / 8)
                    cellHeight: 36
                    model: dialog.filteredEmojis
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Item {
                        id: emojiCell
                        required property var modelData
                        width: emojiGrid.cellWidth
                        height: emojiGrid.cellHeight

                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: 2
                            radius: theme.leatherEnabled ? 4 : Math.max(theme.radius, 7)
                            color: dialog.selectedIcon === emojiCell.modelData.e
                                   ? theme.accent
                                   : (emojiCellHover.hovered ? theme.surfaceElevated : "transparent")
                            border.width: dialog.selectedIcon === emojiCell.modelData.e ? 1 : 0
                            border.color: theme.leatherEnabled ? theme.brassHighlight : theme.accent

                            Text {
                                anchors.centerIn: parent
                                text: emojiCell.modelData.e
                                font.pixelSize: 18
                            }

                            ToolTip.visible: emojiCellHover.hovered
                            ToolTip.text: emojiCell.modelData.n
                            ToolTip.delay: 250

                            HoverHandler { id: emojiCellHover }
                            TapHandler {
                                onTapped: {
                                    dialog.selectedIcon = emojiCell.modelData.e;
                                    customEmojiField.text = "";
                                }
                            }
                        }
                    }
                }

                Label {
                    anchors.centerIn: parent
                    visible: dialog.filteredEmojis.length === 0
                    text: qsTr("No matching icons — paste any emoji below.")
                    color: theme.muted
                    font.pixelSize: 11
                    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    text: qsTr("Or custom:")
                    color: theme.muted
                    font.pixelSize: 11
                }

                UiTextField {
                    id: customEmojiField
                    Layout.fillWidth: true
                    implicitHeight: 29
                    font.pixelSize: 11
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
                UiButton {
                    text: qsTr("Cancel")
                    onClicked: dialog.close()
                }
                UiButton {
                    highlighted: true
                    text: dialog.editExisting ? qsTr("Save Changes") : qsTr("Create Journal")
                    enabled: nameField.text.trim().length > 0
                    onClicked: dialog.submit()
                }
            }
        }
    }
}
