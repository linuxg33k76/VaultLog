import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: dialog
    title: qsTr("Welcome to MyJournal")
    modal: true
    closePolicy: Popup.NoAutoClose
    anchors.centerIn: parent
    width: Math.min(540, parent ? parent.width - 32 : 540)
    height: Math.min(setupCol.implicitHeight + footerRow.implicitHeight + 140, parent ? parent.height - 32 : 520)

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property string errorText: ""

    Connections {
        target: backend
        function onSetupDataRootPicked(path) {
            if (path && path !== "") {
                folderField.text = path;
                dialog.errorText = "";
            }
        }
    }

    onAboutToShow: {
        errorText = "";
        folderField.text = backend.dataRoot !== "" ? backend.dataRoot : backend.defaultSuggestedDataRoot;
    }

    function confirmPath(targetPath) {
        var trimmed = targetPath.trim();
        if (trimmed.length === 0) {
            errorText = qsTr("Please select or enter a primary storage folder.");
            return;
        }
        errorText = "";
        if (backend.completeDataRootSetup(trimmed))
            close();
        else
            errorText = backend.statusMessage;
    }

    background: Rectangle {
        color: theme.surface
        border.color: theme.border
        border.width: 1
        radius: Math.max(theme.radius, 8)
    }

    contentItem: ScrollView {
        clip: true
        contentWidth: availableWidth

        ColumnLayout {
            id: setupCol
            width: parent.width
            spacing: 12

            Label {
                Layout.fillWidth: true
                text: qsTr("Choose Your Primary Journal Folder")
                color: theme.foreground
                font.bold: true
                font.pixelSize: 15
                wrapMode: Text.Wrap
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("All journals, Markdown entries, compressed photos/PDFs, and your personal dictionary are stored here. You can pick a local folder or a cloud-synced folder (Dropbox, Google Drive, iCloud, Syncthing) and change it anytime in Settings.")
                color: theme.muted
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                spacing: 8

                TextField {
                    id: folderField
                    Layout.fillWidth: true
                    placeholderText: qsTr("Primary journal folder path")
                    onTextEdited: dialog.errorText = ""
                    onAccepted: dialog.confirmPath(text)
                }

                Button {
                    text: qsTr("Browse...")
                    onClicked: backend.pickSetupDataRoot()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: previewLbl.implicitHeight + 16
                radius: Math.min(6, Math.max(theme.radius, 3))
                color: theme.surfaceElevated
                border.color: theme.border
                border.width: 1

                Label {
                    id: previewLbl
                    anchors.fill: parent
                    anchors.margins: 8
                    text: qsTr("Layout: %1/<Journal>/<YYYY>/<MM>/YYYY-MM-DD-01.md + Assets/")
                              .arg(folderField.text.trim() || backend.defaultSuggestedDataRoot)
                    color: theme.muted
                    font.pixelSize: 11
                    wrapMode: Text.Wrap
                }
            }

            Label {
                Layout.fillWidth: true
                visible: dialog.errorText !== ""
                text: dialog.errorText
                color: "#e06c75"
                font.pixelSize: 11
                wrapMode: Text.Wrap
            }
        }
    }

    footer: Item {
        implicitHeight: footerRow.implicitHeight + 24

        RowLayout {
            id: footerRow
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 24
            anchors.topMargin: 6
            anchors.bottomMargin: 16
            spacing: 8

            Button {
                text: qsTr("Use Default Folder")
                onClicked: dialog.confirmPath(backend.defaultSuggestedDataRoot)
            }

            Item { Layout.fillWidth: true }

            Button {
                highlighted: true
                text: qsTr("Use Selected Folder")
                enabled: folderField.text.trim().length > 0
                onClicked: dialog.confirmPath(folderField.text)
            }
        }
    }
}
