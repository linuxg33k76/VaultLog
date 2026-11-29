import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: root
    required property var modelData
    required property bool selected
    signal clicked()
    signal contextMenuRequested(real globalX, real globalY)

    readonly property var entry: modelData || ({})
    implicitHeight: Math.max(88, contentRow.implicitHeight + 22)

    Rectangle {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        anchors.topMargin: 3
        anchors.bottomMargin: 3
        radius: Math.min(8, Math.max(theme.radius, 4))
        color: selected ? theme.surfaceElevated : (hoverHandler.hovered ? theme.surface : "transparent")
        border.width: selected ? 1 : 0
        border.color: selected ? theme.accent : "transparent"

        RowLayout {
            id: contentRow
            anchors.fill: parent
            anchors.margins: 11
            spacing: 10

            // DayOne-style left date badge
            Rectangle {
                Layout.preferredWidth: 44
                Layout.preferredHeight: 50
                Layout.alignment: Qt.AlignTop
                radius: Math.min(6, Math.max(theme.radius, 2))
                color: selected ? theme.accent : theme.surfaceElevated

                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 0

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: root.entry.dayNumber || ""
                        color: selected ? theme.accentForeground : theme.foreground
                        font.pixelSize: 17
                        font.bold: true
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: (root.entry.dayShort || "").toUpperCase()
                        color: selected ? theme.accentForeground : theme.muted
                        font.pixelSize: 10
                        font.bold: true
                    }
                }
            }

            // Entry text & metadata
            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: 3

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Text {
                        Layout.fillWidth: true
                        text: root.entry.title || qsTr("Untitled Entry")
                        color: theme.foreground
                        font.pixelSize: 13
                        font.bold: true
                        elide: Text.ElideRight
                    }

                    Text {
                        text: root.entry.moonEmoji || ""
                        font.pixelSize: 12
                        visible: text !== ""
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: root.entry.excerpt || ""
                    color: theme.muted
                    font.pixelSize: 12
                    maximumLineCount: 2
                    wrapMode: Text.Wrap
                    elide: Text.ElideRight
                    visible: text !== ""
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Text {
                        text: root.entry.timeText || ""
                        color: theme.muted
                        font.pixelSize: 11
                    }

                    Text {
                        text: "• " + (root.entry.journal || "")
                        color: theme.accent
                        font.pixelSize: 11
                        visible: backend.activeJournal === "" && (root.entry.journal || "") !== ""
                    }

                    Text {
                        Layout.fillWidth: true
                        text: {
                            var parts = [];
                            if (root.entry.weather) parts.push(root.entry.weather);
                            if (root.entry.location) parts.push(root.entry.location);
                            return parts.join(" · ");
                        }
                        color: theme.muted
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        visible: text !== ""
                    }
                }
            }

            // Optional thumbnail
            Rectangle {
                Layout.preferredWidth: 50
                Layout.preferredHeight: 50
                Layout.alignment: Qt.AlignVCenter
                radius: Math.min(6, Math.max(theme.radius, 2))
                color: theme.surfaceElevated
                clip: true
                visible: !!(root.entry.thumbnailUrl)

                Image {
                    anchors.fill: parent
                    source: root.entry.thumbnailUrl || ""
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    sourceSize.width: 100
                    sourceSize.height: 100
                }
            }
        }

        HoverHandler { id: hoverHandler }
        TapHandler { onTapped: root.clicked() }
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: function(eventPoint) {
                var pt = root.mapToItem(null, eventPoint.position.x, eventPoint.position.y);
                root.contextMenuRequested(pt.x, pt.y);
            }
        }
    }
}
