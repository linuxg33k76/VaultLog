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
    implicitHeight: Math.max(84, contentRow.implicitHeight + 22)
    activeFocusOnTab: true
    Accessible.role: Accessible.ListItem
    Accessible.name: (entry.title || qsTr("Untitled Entry"))
                     + (entry.dayNumber ? (", " + entry.dayNumber + " " + (entry.dayShort || "")) : "")
                     + (entry.journal ? (", " + entry.journal) : "")
                     + (entry.isSyncConflict ? (", " + qsTr("Sync conflict")) : "")
    Keys.onReturnPressed: root.clicked()
    Keys.onSpacePressed: root.clicked()

    Rectangle {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        anchors.topMargin: 3
        anchors.bottomMargin: 3
        radius: theme.leatherEnabled ? 5 : Math.max(theme.radius, 10)
        color: selected
               ? (theme.isPaperMode ? Qt.darker(theme.pageBg, 1.08) : theme.surfaceElevated)
               : (hoverHandler.hovered ? theme.pageSurface : "transparent")
        border.width: root.activeFocus ? 2 : (selected ? 1 : (hoverHandler.hovered && theme.leatherEnabled ? 1 : 0))
        border.color: (selected || root.activeFocus)
                      ? theme.pageAccent
                      : (hoverHandler.hovered ? theme.pageBorder : "transparent")

        // Subtle left accent bar on selected card (PipMark / tabbed slip cue)
        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.topMargin: 6
            anchors.bottomMargin: 6
            width: 2
            radius: 1
            color: theme.pageAccent
            visible: selected && theme.leatherEnabled
        }

        // Hairline bottom divider between index slips in leather mode
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            height: 1
            color: theme.pageRule
            opacity: 0.35
            visible: theme.leatherEnabled && !selected && !hoverHandler.hovered
        }

        RowLayout {
            id: contentRow
            anchors.fill: parent
            anchors.margins: 10
            spacing: 10

            // Rubber-stamp / DayOne date badge
            Rectangle {
                Layout.preferredWidth: 42
                Layout.preferredHeight: 46
                Layout.alignment: Qt.AlignTop
                radius: theme.leatherEnabled ? 4 : Math.max(theme.radius, 8)
                color: selected ? theme.accent : theme.pageSurface
                border.width: theme.leatherEnabled ? 1 : 0
                border.color: selected ? theme.accent : theme.pageBorder

                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 0

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: root.entry.dayNumber || ""
                        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                        color: selected ? theme.accentForeground : theme.pageInk
                        font.pixelSize: 16
                        font.bold: true
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: (root.entry.dayShort || "").toUpperCase()
                        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                        font.letterSpacing: theme.leatherEnabled ? 0.5 : 0
                        color: selected ? theme.accentForeground : theme.pageMuted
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
                        font.family: theme.titleFontFamily
                        color: theme.pageInk
                        font.pixelSize: 12
                        font.bold: true
                        elide: Text.ElideRight
                    }

                    Rectangle {
                        visible: !!root.entry.isSyncConflict
                        implicitWidth: conflictPillLbl.implicitWidth + 10
                        implicitHeight: 18
                        radius: 3
                        color: theme.warning

                        Text {
                            id: conflictPillLbl
                            anchors.centerIn: parent
                            text: qsTr("CONFLICT")
                            font.family: theme.uiFontFamily
                            font.letterSpacing: 0.4
                            color: theme.warningForeground
                            font.pixelSize: 10
                            font.bold: true
                        }
                    }

                    Text {
                        text: root.entry.moonEmoji || ""
                        font.pixelSize: 11
                        visible: text !== ""
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: root.entry.excerpt || ""
                    font.family: theme.isPaperMode ? theme.editorFontFamily : ""
                    color: theme.pageMuted
                    font.pixelSize: 11
                    maximumLineCount: 2
                    wrapMode: Text.Wrap
                    elide: Text.ElideRight
                    visible: text !== ""
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 5

                    Text {
                        text: root.entry.timeText || ""
                        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                        color: theme.pageMuted
                        font.pixelSize: 11
                    }

                    Text {
                        text: "• " + (root.entry.journal || "")
                        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                        color: theme.pageAccent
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
                        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                        color: theme.pageMuted
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        visible: text !== ""
                    }
                }
            }

            // Polaroid-framed thumbnail
            Rectangle {
                Layout.preferredWidth: 48
                Layout.preferredHeight: 48
                Layout.alignment: Qt.AlignVCenter
                radius: theme.leatherEnabled ? 2 : Math.max(theme.radius, 8)
                color: theme.pageCardBg
                border.width: theme.leatherEnabled ? 2 : 0
                border.color: theme.pageCardBorder
                rotation: theme.leatherEnabled ? 1.2 : 0
                clip: true
                visible: !!(root.entry.thumbnailUrl)

                Image {
                    id: thumbImg
                    anchors.fill: parent
                    anchors.margins: theme.leatherEnabled ? 2 : 0
                    source: root.entry.thumbnailUrl || ""
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    sourceSize.width: 100
                    sourceSize.height: 100
                }
                Text {
                    anchors.centerIn: parent
                    visible: thumbImg.status === Image.Loading || thumbImg.status === Image.Error
                    text: thumbImg.status === Image.Error ? "⚠" : "⋯"
                    color: thumbImg.status === Image.Error ? theme.danger : theme.pageMuted
                    font.pixelSize: 13
                    Accessible.name: thumbImg.status === Image.Error
                                     ? qsTr("Thumbnail failed to load")
                                     : qsTr("Loading thumbnail")
                }
            }
        }

        HoverHandler { id: hoverHandler }
        TapHandler {
            acceptedButtons: Qt.LeftButton
            onTapped: root.clicked()
        }
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: function(eventPoint) {
                var pt = root.mapToItem(null, eventPoint.position.x, eventPoint.position.y);
                root.contextMenuRequested(pt.x, pt.y);
            }
        }
    }
}
