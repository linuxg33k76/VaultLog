import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: dialog
    title: qsTr("Import & Export")
    modal: true
    anchors.centerIn: parent
    width: Math.min(540, parent ? parent.width - 32 : 540)
    height: Math.min(impExpCol.implicitHeight + footerCol.implicitHeight + 100, parent ? parent.height - 32 : 700)

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property var exportJournalOptions: []
    property string selectedDayOnePath: ""
    property string dayOneSelectedIcon: "📓"
    property bool dayOneNameEdited: false

    readonly property var dayOneIconChoices: [
        "📓", "📔", "📕", "📗", "📘", "📙", "✍️", "🌿",
        "🏔️", "✈️", "💼", "❤️", "🌟", "🔥", "🌙", "☀️"
    ]

    function fileBaseLabel(p) {
        if (!p || p === "")
            return qsTr("No file selected");
        var parts = p.split("/");
        return parts[parts.length - 1] || p;
    }

    Connections {
        target: backend
        function onDayOneImportFileSelected(path, suggestedJournal) {
            dialog.selectedDayOnePath = path;
            if (!dialog.dayOneNameEdited && suggestedJournal !== "")
                dayOneTargetField.text = suggestedJournal;
        }
    }

    onAboutToShow: {
        var list = [qsTr("All Journals")];
        for (var i = 0; i < backend.journals.length; ++i)
            list.push(backend.journals[i]);
        exportJournalOptions = list;
        if (backend.activeJournal !== "") {
            var idx = list.indexOf(backend.activeJournal);
            exportJournalBox.currentIndex = idx >= 0 ? idx : 0;
        } else {
            exportJournalBox.currentIndex = 0;
        }
        selectedDayOnePath = "";
        dayOneSelectedIcon = "📓";
        dayOneNameEdited = false;
        dayOneTargetField.text = "DayOne";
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
            id: impExpCol
            width: parent.width
            spacing: 10

        Label {
            text: qsTr("Import from Obsidian Vault")
            color: theme.foreground
            font.bold: true
            font.pixelSize: 13
        }

        Label {
            Layout.fillWidth: true
            text: qsTr("Imports Markdown notes, frontmatter, #tags, and compresses embedded images/PDFs into Year/Month/Assets.")
            color: theme.muted
            font.pixelSize: 11
            wrapMode: Text.Wrap
        }

        Label {
            text: qsTr("Imported journal name:")
            color: theme.foreground
            font.pixelSize: 11
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            TextField {
                id: obsidianTargetField
                Layout.fillWidth: true
                text: "Obsidian"
                enabled: !backend.importExportBusy
                placeholderText: qsTr("Enter new or existing journal name")
            }
            Button {
                highlighted: true
                text: qsTr("Choose Vault Folder...")
                enabled: obsidianTargetField.text.trim().length > 0 && !backend.importExportBusy
                onClicked: backend.importObsidianDialog(obsidianTargetField.text.trim())
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

        Label {
            text: qsTr("Import from DayOne")
            color: theme.foreground
            font.bold: true
            font.pixelSize: 13
        }

        Label {
            Layout.fillWidth: true
            text: qsTr("Imports DayOne JSON (.zip export or Journal.json) with dates, weather, locations, tags, photos, and PDFs into a new or existing journal.")
            color: theme.muted
            font.pixelSize: 11
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 36
                radius: Math.min(6, Math.max(theme.radius, 3))
                color: theme.surfaceElevated
                border.color: theme.border
                border.width: 1

                Text {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    verticalAlignment: Text.AlignVCenter
                    text: dialog.selectedDayOnePath !== "" ? dialog.fileBaseLabel(dialog.selectedDayOnePath) : qsTr("No .zip or Journal.json selected")
                    color: dialog.selectedDayOnePath !== "" ? theme.foreground : theme.muted
                    font.pixelSize: 12
                    elide: Text.ElideMiddle
                }
            }

            Button {
                text: qsTr("Choose .zip / JSON...")
                enabled: !backend.importExportBusy
                onClicked: backend.pickDayOneImportFile()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Label {
                text: qsTr("Journal name:")
                color: theme.foreground
                font.pixelSize: 12
            }

            Rectangle {
                id: dayOneIconBtn
                Layout.preferredWidth: 38
                Layout.preferredHeight: 38
                radius: Math.min(6, Math.max(theme.radius, 3))
                color: theme.surfaceElevated
                border.color: dayOneIconPopup.visible ? theme.accent : theme.border
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: dialog.dayOneSelectedIcon
                    font.pixelSize: 17
                }

                ToolTip.visible: dayOneIconHover.hovered
                ToolTip.text: qsTr("Choose journal icon")
                HoverHandler { id: dayOneIconHover }
                TapHandler { onTapped: dayOneIconPopup.open() }

                Popup {
                    id: dayOneIconPopup
                    y: dayOneIconBtn.height + 4
                    padding: 6
                    background: Rectangle {
                        color: theme.surfaceElevated
                        border.color: theme.border
                        border.width: 1
                        radius: Math.max(theme.radius, 6)
                    }
                    contentItem: GridLayout {
                        columns: 4
                        rowSpacing: 4
                        columnSpacing: 4
                        Repeater {
                            model: dialog.dayOneIconChoices
                            delegate: Rectangle {
                                required property string modelData
                                Layout.preferredWidth: 30
                                Layout.preferredHeight: 28
                                radius: 4
                                color: dialog.dayOneSelectedIcon === modelData ? theme.accent : "transparent"
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData
                                    font.pixelSize: 15
                                }
                                TapHandler {
                                    onTapped: {
                                        dialog.dayOneSelectedIcon = modelData;
                                        dayOneIconPopup.close();
                                    }
                                }
                            }
                        }
                    }
                }
            }

            TextField {
                id: dayOneTargetField
                Layout.fillWidth: true
                text: "DayOne"
                enabled: !backend.importExportBusy
                placeholderText: qsTr("Name for imported journal")
                onTextEdited: dialog.dayOneNameEdited = true
            }

            Button {
                id: existingJournalBtn
                text: qsTr("Existing ▾")
                enabled: backend.journals.length > 0 && !backend.importExportBusy
                onClicked: existingJournalMenu.popup(existingJournalBtn, 0, existingJournalBtn.height + 4)

                Menu {
                    id: existingJournalMenu
                    Material.theme: theme.isDark ? Material.Dark : Material.Light
                    Material.accent: theme.accent
                    Instantiator {
                        model: backend.journals
                        delegate: MenuItem {
                            required property string modelData
                            text: (backend.journalIcons[modelData] || "📓") + " " + modelData
                            onTriggered: {
                                dayOneTargetField.text = modelData;
                                dialog.dayOneSelectedIcon = backend.journalIcons[modelData] || "📓";
                                dialog.dayOneNameEdited = true;
                            }
                        }
                        onObjectAdded: function(index, obj) { existingJournalMenu.insertItem(index, obj) }
                        onObjectRemoved: function(index, obj) { existingJournalMenu.removeItem(obj) }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Button {
                highlighted: true
                enabled: dialog.selectedDayOnePath !== "" && dayOneTargetField.text.trim().length > 0 && !backend.importExportBusy
                text: backend.importExportBusy
                      ? qsTr("Working...")
                      : qsTr("Import into \"%1\"").arg(dayOneTargetField.text.trim() || qsTr("DayOne"))
                onClicked: backend.startDayOneImport(dialog.selectedDayOnePath, dayOneTargetField.text.trim(), dialog.dayOneSelectedIcon)
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

        Label {
            text: qsTr("Export to DayOne (.zip)")
            color: theme.foreground
            font.bold: true
            font.pixelSize: 13
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            ComboBox {
                id: exportJournalBox
                Layout.fillWidth: true
                enabled: !backend.importExportBusy
                model: dialog.exportJournalOptions
            }
            Button {
                highlighted: true
                text: qsTr("Export DayOne .zip...")
                enabled: backend.totalEntries > 0 && !backend.importExportBusy
                onClicked: {
                    var j = exportJournalBox.currentIndex > 0 ? dialog.exportJournalOptions[exportJournalBox.currentIndex] : "";
                    backend.exportDayOneDialog(j);
                }
            }
        }
        }
    }

    footer: Item {
        implicitHeight: footerCol.implicitHeight + 24

        ColumnLayout {
            id: footerCol
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 24
            anchors.topMargin: 6
            anchors.bottomMargin: 16
            spacing: 8

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: workingCol.implicitHeight + 14
                radius: Math.max(theme.radius, 6)
                color: theme.surfaceElevated
                border.color: theme.accent
                border.width: 1
                visible: backend.importExportBusy

                ColumnLayout {
                    id: workingCol
                    anchors.fill: parent
                    anchors.margins: 7
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        BusyIndicator {
                            Layout.preferredWidth: 22
                            Layout.preferredHeight: 22
                            running: backend.importExportBusy
                        }

                        Label {
                            Layout.fillWidth: true
                            text: backend.importExportStatusText !== "" ? backend.importExportStatusText : qsTr("Working...")
                            color: theme.foreground
                            font.bold: true
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }

                    ProgressBar {
                        Layout.fillWidth: true
                        from: 0.0
                        to: 1.0
                        indeterminate: backend.importExportProgress < 0
                        value: backend.importExportProgress >= 0 ? backend.importExportProgress : 0
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                text: backend.importExportMessage
                color: theme.accent
                font.pixelSize: 11
                wrapMode: Text.Wrap
                visible: text !== "" && !backend.importExportBusy
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button {
                    text: qsTr("Close")
                    onClicked: dialog.close()
                }
            }
        }
    }
}
