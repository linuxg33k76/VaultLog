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
    height: Math.min(impExpCol.implicitHeight + 90, parent ? parent.height - 32 : 560)

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property var exportJournalOptions: []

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
            spacing: 14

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

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            TextField {
                id: obsidianTargetField
                Layout.fillWidth: true
                text: "Obsidian"
                placeholderText: qsTr("Target journal name")
            }
            Button {
                highlighted: true
                text: qsTr("Choose Vault Folder...")
                onClicked: backend.importObsidianDialog(obsidianTargetField.text)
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
            text: qsTr("Imports DayOne JSON (.zip export or Journal.json) with dates, weather, locations, tags, photos, and PDFs.")
            color: theme.muted
            font.pixelSize: 11
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            TextField {
                id: dayOneTargetField
                Layout.fillWidth: true
                text: "DayOne"
                placeholderText: qsTr("Target journal name")
            }
            Button {
                highlighted: true
                text: qsTr("Choose DayOne .zip / JSON...")
                onClicked: backend.importDayOneDialog(dayOneTargetField.text)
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
                model: dialog.exportJournalOptions
            }
            Button {
                highlighted: true
                text: qsTr("Export DayOne .zip...")
                enabled: backend.totalEntries > 0
                onClicked: {
                    var j = exportJournalBox.currentIndex > 0 ? dialog.exportJournalOptions[exportJournalBox.currentIndex] : "";
                    backend.exportDayOneDialog(j);
                }
            }
        }

        Label {
            Layout.fillWidth: true
            text: backend.importExportMessage
            color: theme.accent
            font.pixelSize: 11
            wrapMode: Text.Wrap
            visible: text !== ""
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
