import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: dialog
    title: qsTr("Spelling & Grammar Check")
    modal: true
    anchors.centerIn: parent
    width: Math.min(580, parent ? parent.width - 40 : 580)
    height: Math.min(540, parent ? parent.height - 40 : 540)

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    signal jumpToRange(int start, int length)

    background: Rectangle {
        color: theme.surface
        border.color: theme.border
        border.width: 1
        radius: Math.max(theme.radius, 6)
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
                font.pixelSize: 13
            }

            Button {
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
            radius: Math.min(6, Math.max(theme.radius, 3))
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

                Button {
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
                required property var modelData
                width: ListView.view.width
                height: itemCol.implicitHeight + 16
                radius: Math.min(6, Math.max(theme.radius, 3))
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
                            height: 20
                            radius: Math.min(4, Math.max(theme.radius, 2))
                            color: modelData.kind === "spell" ? "#d85a4e" : "#cca46d"

                            Text {
                                id: kindLbl
                                anchors.centerIn: parent
                                text: modelData.kind === "spell" ? qsTr("Spelling") : qsTr("Grammar")
                                color: "black"
                                font.pixelSize: 10
                                font.bold: true
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: modelData.message
                            color: theme.foreground
                            font.pixelSize: 12
                            font.bold: true
                            elide: Text.ElideRight
                        }

                        Button {
                            flat: true
                            text: qsTr("Locate")
                            font.pixelSize: 11
                            onClicked: dialog.jumpToRange(modelData.start, modelData.length)
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: 6

                        Repeater {
                            model: modelData.kind === "spell"
                                   ? (modelData.suggestions || [])
                                   : (modelData.replacement ? [modelData.replacement] : [])
                            delegate: Button {
                                required property string modelData
                                height: 26
                                highlighted: true
                                text: modelData
                                font.pixelSize: 11
                                onClicked: backend.applyTextReplacement(
                                    parent.parent.parent.modelData.start,
                                    parent.parent.parent.modelData.length,
                                    modelData)
                            }
                        }

                        Button {
                            height: 26
                            visible: modelData.kind === "spell"
                            text: qsTr("Add to Dictionary")
                            font.pixelSize: 11
                            onClicked: backend.addWordToPersonalDictionary(modelData.word)
                        }

                        Button {
                            height: 26
                            visible: modelData.kind === "spell"
                            text: qsTr("Ignore")
                            font.pixelSize: 11
                            onClicked: backend.ignoreWordForSession(modelData.word)
                        }

                        Button {
                            height: 26
                            visible: modelData.kind === "grammar"
                            text: qsTr("Ignore Rule")
                            font.pixelSize: 11
                            onClicked: backend.ignoreGrammarRule(modelData.ruleId)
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
            Button {
                highlighted: true
                text: qsTr("Close")
                onClicked: dialog.close()
            }
        }
    }
}
