import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: overlay
    anchors.fill: parent
    color: Qt.rgba(0, 0, 0, 0.65)
    visible: false
    z: 50

    TapHandler { onTapped: overlay.visible = false }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(440, parent.width - 32)
        height: Math.min(contentCol.implicitHeight + 36, parent.height - 32)
        radius: Math.max(theme.radius, 12)
        color: theme.surface
        border.color: theme.border
        border.width: 1

        TapHandler { }

        ScrollView {
            anchors.fill: parent
            anchors.margins: 20
            clip: true
            contentWidth: availableWidth

            ColumnLayout {
                id: contentCol
                width: parent.width
                spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Keyboard Shortcuts")
                    color: theme.foreground
                    font.pixelSize: 14
                    font.bold: true
                }
                UiButton {
                    flat: true
                    implicitWidth: 28
                    implicitHeight: 26
                    leftPadding: 0
                    rightPadding: 0
                    text: "✕"
                    onClicked: overlay.visible = false
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 16
                rowSpacing: 8

                Repeater {
                    model: [
                        { key: "Ctrl + N", desc: qsTr("New journal entry") },
                        { key: "Ctrl + S", desc: qsTr("Save current entry") },
                        { key: "Ctrl + E", desc: qsTr("Cycle Edit / Split / Preview") },
                        { key: "Ctrl + M", desc: qsTr("Toggle Map View") },
                        { key: "Ctrl + P", desc: qsTr("Print / Export to PDF") },
                        { key: "Ctrl + F", desc: qsTr("Focus search bar") },
                        { key: "Ctrl + ,", desc: qsTr("Open Settings") },
                        { key: "F1 / ?", desc: qsTr("Show or hide this help") },
                        { key: "Ctrl + Q / Q", desc: qsTr("Quit MyJournal") }
                    ]
                    delegate: RowLayout {
                        Layout.columnSpan: 2
                        Layout.fillWidth: true
                        spacing: 12

                        Rectangle {
                            Layout.preferredWidth: 102
                            Layout.preferredHeight: 22
                            radius: Math.max(theme.radius, 6)
                            color: theme.surfaceElevated
                            border.color: theme.border
                            border.width: 1

                            Text {
                                anchors.centerIn: parent
                                text: modelData.key
                                color: theme.accent
                                font.pixelSize: 10
                                font.bold: true
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: modelData.desc
                            color: theme.foreground
                            font.pixelSize: 11
                        }
                    }
                }
            }
            }
        }
    }
}
