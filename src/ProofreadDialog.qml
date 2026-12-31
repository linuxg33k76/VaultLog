import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: dialog
    title: qsTr("Spelling & Grammar Check")
    modal: true
    anchors.centerIn: parent
    width: Math.min(540, parent ? parent.width - 40 : 540)
    height: Math.min(510, parent ? parent.height - 40 : 510)
    padding: 16
    header: UiDialogHeader { title: dialog.title }

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    signal jumpToRange(int start, int length)

    onOpened: backend.prepareProofreadSuggestions()

    background: Rectangle {
        color: theme.surface
        border.color: theme.border
        border.width: 1
        radius: Math.max(theme.radius, 12)
    }

    contentItem: ColumnLayout {
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Label {
                Layout.fillWidth: true
                text: qsTr("%1 spelling · %2 grammar issues")
                          .arg(backend.spellIssueCount)
                          .arg(backend.grammarIssueCount)
                color: theme.foreground
                font.bold: true
                font.pixelSize: 12
            }

            UiButton {
                flat: true
                text: qsTr("Dictionary Settings")
                font.pixelSize: 11
                onClicked: {
                    dialog.close();
                    settingsDialog.open();
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: dictWarnText.implicitHeight + 16
            radius: Math.max(theme.radius, 8)
            color: theme.surfaceElevated
            visible: backend.spellCheckEnabled && !backend.hasSpellDictionary

            RowLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 8

                Text {
                    id: dictWarnText
                    Layout.fillWidth: true
                    text: qsTr("No Hunspell dictionary installed. Download en_US to ~/.local/share/hunspell for spelling checks.")
                    color: theme.muted
                    font.pixelSize: 11
                    wrapMode: Text.Wrap
                }

                UiButton {
                    highlighted: true
                    text: backend.downloadingDictionary ? qsTr("Downloading...") : qsTr("Download en_US")
                    enabled: !backend.downloadingDictionary
                    font.pixelSize: 11
                    onClicked: backend.downloadEnUsDictionary()
                }
            }
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            model: backend.proofreadIssues

            delegate: Rectangle {
                id: issueCard
                required property var modelData
                width: ListView.view.width
                height: itemCol.implicitHeight + 16
                radius: Math.max(theme.radius, 10)
                color: theme.surfaceElevated
                border.color: theme.border
                border.width: 1

                ColumnLayout {
                    id: itemCol
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Rectangle {
                            width: kindLbl.implicitWidth + 10
                            height: 19
                            radius: Math.max(theme.radius, 6)
                            color: issueCard.modelData.kind === "spell" ? theme.danger : theme.warning

                            Text {
                                id: kindLbl
                                anchors.centerIn: parent
                                text: issueCard.modelData.kind === "spell" ? qsTr("Spelling") : qsTr("Grammar")
                                color: issueCard.modelData.kind === "spell" ? theme.dangerForeground : theme.warningForeground
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: issueCard.modelData.message
                            color: theme.foreground
                            font.pixelSize: 12
                            font.bold: true
                            elide: Text.ElideRight
                        }

                        UiButton {
                            flat: true
                            implicitHeight: 24
                            text: qsTr("Locate")
                            font.pixelSize: 11
                            onClicked: dialog.jumpToRange(issueCard.modelData.start, issueCard.modelData.length)
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: 6

                        Repeater {
                            model: issueCard.modelData.kind === "spell"
                                   ? (issueCard.modelData.suggestions || [])
                                   : (issueCard.modelData.replacement ? [issueCard.modelData.replacement] : [])
                            delegate: UiButton {
                                required property string modelData
                                implicitHeight: 24
                                highlighted: true
                                text: modelData
                                font.pixelSize: 11
                                onClicked: backend.applyTextReplacement(
                                    issueCard.modelData.start,
                                    issueCard.modelData.length,
                                    modelData)
                            }
                        }

                        UiButton {
                            implicitHeight: 24
                            visible: issueCard.modelData.kind === "spell"
                            text: qsTr("Add to Dictionary")
                            font.pixelSize: 11
                            onClicked: backend.addWordToPersonalDictionary(issueCard.modelData.word)
                        }

                        UiButton {
                            implicitHeight: 24
                            visible: issueCard.modelData.kind === "spell"
                            text: qsTr("Ignore")
                            font.pixelSize: 11
                            onClicked: backend.ignoreWordForSession(issueCard.modelData.word)
                        }

                        UiButton {
                            implicitHeight: 24
                            visible: issueCard.modelData.kind === "grammar"
                            text: qsTr("Ignore Rule")
                            font.pixelSize: 11
                            onClicked: backend.ignoreGrammarRule(issueCard.modelData.ruleId)
                        }
                    }
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                visible: parent.count === 0
                spacing: 6

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "✓"
                    color: theme.accent
                    font.pixelSize: 28
                    font.bold: true
                }
                Text {
                    text: qsTr("No spelling or grammar issues found in this entry.")
                    color: theme.muted
                    font.pixelSize: 12
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            UiButton {
                highlighted: true
                text: qsTr("Close")
                onClicked: dialog.close()
            }
        }
    }
}
