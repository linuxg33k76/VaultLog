import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: dialog
    title: qsTr("Welcome to VaultLog")
    modal: true
    closePolicy: Popup.NoAutoClose
    anchors.centerIn: parent
    width: Math.min(520, parent ? parent.width - 32 : 520)
    height: Math.min(setupCol.implicitHeight + footerRow.implicitHeight + 110, parent ? parent.height - 32 : 500)
    padding: 16
    header: UiDialogHeader { title: dialog.title }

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
        radius: Math.max(theme.radius, 12)
    }

    contentItem: ScrollView {
        clip: true
        contentWidth: availableWidth

        ColumnLayout {
            id: setupCol
            width: parent.width
            spacing: 10

            Label {
                Layout.fillWidth: true
                text: qsTr("Choose Your Primary Journal Folder")
                color: theme.foreground
                font.bold: true
                font.pixelSize: 14
                wrapMode: Text.Wrap
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("All journals, Markdown entries, compressed photos/PDFs, and your personal dictionary are stored here. You can pick a local folder or a cloud-synced folder (Dropbox, Google Drive, iCloud, Syncthing) and change it anytime in Settings.")
                color: theme.muted
                font.pixelSize: 11
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                spacing: 8

                UiTextField {
                    id: folderField
                    Layout.fillWidth: true
                    placeholderText: qsTr("Primary journal folder path")
                    onTextEdited: dialog.errorText = ""
                    onAccepted: dialog.confirmPath(text)
                }

                UiButton {
                    text: qsTr("Browse...")
                    onClicked: backend.pickSetupDataRoot()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: previewLbl.implicitHeight + 16
                radius: Math.max(theme.radius, 8)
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
                color: theme.danger
                font.pixelSize: 11
                wrapMode: Text.Wrap
            }
        }
    }

    footer: Item {
        implicitHeight: footerRow.implicitHeight + 22

        RowLayout {
            id: footerRow
            anchors.fill: parent
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            anchors.topMargin: 4
            anchors.bottomMargin: 14
            spacing: 8

            UiButton {
                text: qsTr("Use Default Folder")
                onClicked: dialog.confirmPath(backend.defaultSuggestedDataRoot)
            }

            Item { Layout.fillWidth: true }

            UiButton {
                highlighted: true
                text: qsTr("Use Selected Folder")
                enabled: folderField.text.trim().length > 0
                onClicked: dialog.confirmPath(folderField.text)
            }
        }
    }
}
