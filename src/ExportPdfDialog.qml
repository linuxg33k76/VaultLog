import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: dialog
    title: qsTr("Print / Export to PDF")
    modal: true
    anchors.centerIn: parent
    width: Math.min(500, parent ? parent.width - 32 : 500)
    height: Math.min(pdfCol.implicitHeight + 76, parent ? parent.height - 32 : 500)
    padding: 16
    header: UiDialogHeader { title: dialog.title }

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property string scopeMode: "full" // "full", "date_range", "file_range"
    property var journalOptions: []
    property var fileOptions: []

    Connections {
        target: backend
        function onPdfExportSucceeded() {
            if (dialog.visible)
                dialog.close();
        }
    }

    function refreshOptions() {
        var jList = [qsTr("All Journals")];
        for (var i = 0; i < backend.journals.length; ++i)
            jList.push(backend.journals[i]);
        journalOptions = jList;

        var selectedJ = journalBox.currentIndex > 0 ? journalOptions[journalBox.currentIndex] : "";
        var fList = [];
        var chrono = backend.journalEntriesChronological;
        for (var k = 0; k < chrono.length; ++k) {
            if (selectedJ === "" || chrono[k].journal === selectedJ)
                fList.push(chrono[k]);
        }
        fileOptions = fList;
        if (fList.length > 0) {
            startFileBox.currentIndex = 0;
            endFileBox.currentIndex = fList.length - 1;
        }
    }

    onAboutToShow: {
        refreshOptions();
        if (backend.activeJournal !== "") {
            var idx = journalOptions.indexOf(backend.activeJournal);
            if (idx >= 0) journalBox.currentIndex = idx;
        } else {
            journalBox.currentIndex = 0;
        }
        refreshOptions();
        var todayStr = Qt.formatDate(new Date(), "yyyy-MM-dd");
        if (toDateField.text === "") toDateField.text = todayStr;
        if (fromDateField.text === "") fromDateField.text = todayStr.slice(0, 8) + "01";
    }

    background: Rectangle {
        color: theme.surface
        border.color: theme.border
        border.width: 1
        radius: Math.max(theme.radius, 12)
    }

    contentItem: ScrollView {
        clip: true
        contentWidth: availableWidth

        ColumnLayout {
            id: pdfCol
            width: parent.width
            spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Label {
                text: qsTr("Journal:")
                color: theme.muted
                font.pixelSize: 11
                Layout.preferredWidth: 74
            }

            UiComboBox {
                id: journalBox
                Layout.fillWidth: true
                model: dialog.journalOptions
                onActivated: dialog.refreshOptions()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Label {
                text: qsTr("Range:")
                color: theme.muted
                font.pixelSize: 11
                Layout.preferredWidth: 74
            }

            Repeater {
                model: [
                    { id: "full", label: qsTr("Full Journal") },
                    { id: "date_range", label: qsTr("Date Range") },
                    { id: "file_range", label: qsTr("File Range") }
                ]
                delegate: UiButton {
                    text: modelData.label
                    highlighted: dialog.scopeMode === modelData.id
                    flat: dialog.scopeMode !== modelData.id
                    font.pixelSize: 11
                    onClicked: dialog.scopeMode = modelData.id
                }
            }
        }

        // Date Range inputs
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            visible: dialog.scopeMode === "date_range"

            UiTextField {
                id: fromDateField
                Layout.fillWidth: true
                placeholderText: qsTr("From (YYYY-MM-DD)")
            }
            UiTextField {
                id: toDateField
                Layout.fillWidth: true
                placeholderText: qsTr("To (YYYY-MM-DD)")
            }
        }

        // File / Entry Range selectors
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8
            visible: dialog.scopeMode === "file_range"

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label {
                    text: qsTr("Start File:")
                    color: theme.muted
                    font.pixelSize: 11
                    Layout.preferredWidth: 74
                }
                UiComboBox {
                    id: startFileBox
                    Layout.fillWidth: true
                    model: dialog.fileOptions
                    textRole: "label"
                    valueRole: "id"
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label {
                    text: qsTr("End File:")
                    color: theme.muted
                    font.pixelSize: 11
                    Layout.preferredWidth: 74
                }
                UiComboBox {
                    id: endFileBox
                    Layout.fillWidth: true
                    model: dialog.fileOptions
                    textRole: "label"
                    valueRole: "id"
                }
            }
        }

        UiSwitch {
            id: pageBreakSwitch
            text: qsTr("Start each entry on a new page")
            checked: false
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
            UiButton {
                text: qsTr("Close")
                onClicked: dialog.close()
            }
            UiButton {
                highlighted: true
                text: qsTr("Export PDF...")
                enabled: dialog.fileOptions.length > 0
                onClicked: {
                    var jFilter = journalBox.currentIndex > 0 ? dialog.journalOptions[journalBox.currentIndex] : "";
                    var sId = (dialog.fileOptions.length > 0 && startFileBox.currentIndex >= 0)
                              ? dialog.fileOptions[startFileBox.currentIndex].id : "";
                    var eId = (dialog.fileOptions.length > 0 && endFileBox.currentIndex >= 0)
                              ? dialog.fileOptions[endFileBox.currentIndex].id : "";
                    backend.exportPdfDialog(
                        jFilter, dialog.scopeMode,
                        fromDateField.text, toDateField.text,
                        sId, eId, pageBreakSwitch.checked);
                }
            }
        }
        }
    }
}
