import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Popup {
    id: popup
    padding: 8
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property var issue: ({})
    property bool hasSelection: false
    property bool hasText: false

    signal replaceRequested(int start, int length, string replacement)
    signal addDictionaryRequested(string word)
    signal ignoreOnceRequested(string word)
    signal ignoreRuleRequested(string ruleId)
    signal formatAction(string actionId)
    signal cutRequested()
    signal copyRequested()
    signal pasteRequested()
    signal selectAllRequested()

    function openAt(globalX, globalY, containerWidth, containerHeight) {
        var w = Math.max(244, contentCol.implicitWidth + 16);
        var h = contentCol.implicitHeight + 16;
        x = Math.max(6, Math.min(globalX, containerWidth - w - 6));
        y = Math.max(6, Math.min(globalY, containerHeight - h - 6));
        open();
    }

    background: Rectangle {
        color: theme.surface
        border.color: theme.leatherEnabled ? theme.leatherEdge : theme.border
        border.width: 1
        radius: theme.leatherEnabled ? 5 : Math.max(theme.radius, 10)
    }

    contentItem: ColumnLayout {
        id: contentCol
        spacing: 6

        // =============================================================
        // 1. TOP: SPELLING & GRAMMAR RECOMMENDATIONS (context-sensitive)
        // =============================================================
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4
            visible: !!(popup.issue && popup.issue.found)

            Text {
                Layout.fillWidth: true
                text: popup.issue && popup.issue.kind === "spell"
                      ? qsTr("SPELLING: \"%1\"").arg(popup.issue.word || "")
                      : qsTr("GRAMMAR")
                color: popup.issue && popup.issue.kind === "spell" ? theme.danger : theme.warning
                font.pixelSize: 11
                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                font.bold: true
                elide: Text.ElideRight
            }

            // Grammar explanation
            Text {
                Layout.fillWidth: true
                Layout.maximumWidth: 230
                visible: !!(popup.issue && popup.issue.kind === "grammar")
                text: popup.issue ? (popup.issue.message || "") : ""
                color: theme.foreground
                font.pixelSize: 11
                wrapMode: Text.Wrap
            }

            // Grammar quick-fix button
            Rectangle {
                Layout.fillWidth: true
                height: 24
                visible: !!(popup.issue && popup.issue.kind === "grammar" && popup.issue.replacement)
                radius: Math.max(theme.radius, 6)
                color: gramHover.hovered ? theme.accent : theme.surfaceElevated

                Text {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    verticalAlignment: Text.AlignVCenter
                    text: qsTr("Fix → \"%1\"").arg(popup.issue ? (popup.issue.replacement || "") : "")
                    color: gramHover.hovered ? theme.accentForeground : theme.foreground
                    font.pixelSize: 11
                    font.bold: true
                    elide: Text.ElideRight
                }
                HoverHandler { id: gramHover }
                TapHandler {
                    onTapped: {
                        popup.replaceRequested(popup.issue.start, popup.issue.length, popup.issue.replacement);
                        popup.close();
                    }
                }
            }

            // Spelling suggestions (up to 4)
            Repeater {
                model: (popup.issue && popup.issue.kind === "spell") ? (popup.issue.suggestions || []).slice(0, 4) : []
                delegate: Rectangle {
                    required property string modelData
                    Layout.fillWidth: true
                    height: 24
                    radius: Math.max(theme.radius, 6)
                    color: sugHover.hovered ? theme.accent : theme.surfaceElevated

                    Text {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: Text.AlignVCenter
                        text: modelData
                        color: sugHover.hovered ? theme.accentForeground : theme.foreground
                        font.pixelSize: 11
                        font.bold: true
                        elide: Text.ElideRight
                    }
                    HoverHandler { id: sugHover }
                    TapHandler {
                        onTapped: {
                            popup.replaceRequested(popup.issue.start, popup.issue.length, modelData);
                            popup.close();
                        }
                    }
                }
            }

            Text {
                visible: !!(popup.issue && popup.issue.kind === "spell" && (!popup.issue.suggestions || popup.issue.suggestions.length === 0))
                text: qsTr("No suggestions available")
                color: theme.muted
                font.pixelSize: 11
            }

            // Dictionary / Ignore row
            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                Rectangle {
                    Layout.fillWidth: true
                    height: 26
                    visible: !!(popup.issue && popup.issue.kind === "spell")
                    radius: Math.max(theme.radius, 6)
                    color: dictHover.hovered ? theme.surfaceElevated : "transparent"
                    border.color: theme.border
                    border.width: 1
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Add to dictionary")

                    Text {
                        anchors.centerIn: parent
                        text: qsTr("+ Dictionary")
                        color: theme.accent
                        font.pixelSize: 11
                        font.bold: true
                    }
                    HoverHandler { id: dictHover }
                    TapHandler {
                        onTapped: {
                            popup.addDictionaryRequested(popup.issue.word);
                            popup.close();
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 26
                    radius: Math.max(theme.radius, 6)
                    color: ignHover.hovered ? theme.surfaceElevated : "transparent"
                    border.color: theme.border
                    border.width: 1
                    Accessible.role: Accessible.Button
                    Accessible.name: popup.issue && popup.issue.kind === "grammar" ? qsTr("Ignore Rule") : qsTr("Ignore Once")

                    Text {
                        anchors.centerIn: parent
                        text: popup.issue && popup.issue.kind === "grammar" ? qsTr("Ignore Rule") : qsTr("Ignore Once")
                        color: theme.muted
                        font.pixelSize: 11
                    }
                    HoverHandler { id: ignHover }
                    TapHandler {
                        onTapped: {
                            if (popup.issue.kind === "grammar")
                                popup.ignoreRuleRequested(popup.issue.ruleId);
                            else
                                popup.ignoreOnceRequested(popup.issue.word);
                            popup.close();
                        }
                    }
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: theme.border; Layout.topMargin: 2 }
        }

        // =============================================================
        // 2. MARKDOWN FORMAT ICON GRID (Compact 7x2)
        // =============================================================
        GridLayout {
            Layout.fillWidth: true
            columns: 7
            columnSpacing: 4
            rowSpacing: 4

            Repeater {
                model: [
                    { id: "h1", icon: "H1", tip: qsTr("Heading 1"), bold: true, italic: false, underline: false, strike: false },
                    { id: "h2", icon: "H2", tip: qsTr("Heading 2"), bold: true, italic: false, underline: false, strike: false },
                    { id: "h3", icon: "H3", tip: qsTr("Heading 3"), bold: true, italic: false, underline: false, strike: false },
                    { id: "bold", icon: "B", tip: qsTr("Bold"), bold: true, italic: false, underline: false, strike: false },
                    { id: "italic", icon: "I", tip: qsTr("Italic"), bold: false, italic: true, underline: false, strike: false },
                    { id: "underline", icon: "U", tip: qsTr("Underline"), bold: false, italic: false, underline: true, strike: false },
                    { id: "strike", icon: "S", tip: qsTr("Strikethrough"), bold: false, italic: false, underline: false, strike: true },
                    { id: "quote", icon: "❝", tip: qsTr("Blockquote"), bold: false, italic: false, underline: false, strike: false },
                    { id: "code", icon: "`", tip: qsTr("Inline Code"), bold: true, italic: false, underline: false, strike: false },
                    { id: "codeblock", icon: "{ }", tip: qsTr("Code Block"), bold: true, italic: false, underline: false, strike: false },
                    { id: "ul", icon: "•", tip: qsTr("Bullet List"), bold: true, italic: false, underline: false, strike: false },
                    { id: "ol", icon: "1.", tip: qsTr("Numbered List"), bold: false, italic: false, underline: false, strike: false },
                    { id: "check", icon: "☑", tip: qsTr("Checklist"), bold: false, italic: false, underline: false, strike: false },
                    { id: "hr", icon: "—", tip: qsTr("Horizontal Rule"), bold: true, italic: false, underline: false, strike: false }
                ]
                delegate: Rectangle {
                    required property var modelData
                    Layout.preferredWidth: 30
                    Layout.preferredHeight: 28
                    radius: theme.leatherEnabled ? 4 : Math.max(theme.radius, 6)
                    color: iconHover.hovered ? theme.accent : theme.surfaceElevated
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.tip

                    Text {
                        anchors.centerIn: parent
                        text: modelData.icon
                        color: iconHover.hovered ? theme.accentForeground : theme.foreground
                        font.pixelSize: 11
                        font.bold: modelData.bold
                        font.italic: modelData.italic
                        font.underline: modelData.underline
                        font.strikeout: modelData.strike
                    }

                    ToolTip.visible: iconHover.hovered
                    ToolTip.text: modelData.tip
                    HoverHandler { id: iconHover }
                    TapHandler {
                        onTapped: {
                            popup.formatAction(modelData.id);
                            popup.close();
                        }
                    }
                }
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

        // =============================================================
        // 3. COMPACT CLIPBOARD ROW
        // =============================================================
        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            Repeater {
                model: [
                    { id: "cut", label: qsTr("Cut"), active: popup.hasSelection },
                    { id: "copy", label: qsTr("Copy"), active: popup.hasSelection },
                    { id: "paste", label: qsTr("Paste"), active: true },
                    { id: "all", label: qsTr("All"), active: popup.hasText }
                ]
                delegate: Rectangle {
                    required property var modelData
                    Layout.fillWidth: true
                    height: 26
                    radius: theme.leatherEnabled ? 4 : Math.max(theme.radius, 6)
                    color: (modelData.active && clipHover.hovered) ? theme.surfaceElevated : "transparent"
                    opacity: modelData.active ? 1.0 : 0.4
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.label

                    Text {
                        anchors.centerIn: parent
                        text: modelData.label
                        color: theme.foreground
                        font.pixelSize: 11
                        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                    }

                    HoverHandler { id: clipHover }
                    TapHandler {
                        enabled: modelData.active
                        onTapped: {
                            if (modelData.id === "cut") popup.cutRequested();
                            else if (modelData.id === "copy") popup.copyRequested();
                            else if (modelData.id === "paste") popup.pasteRequested();
                            else if (modelData.id === "all") popup.selectAllRequested();
                            popup.close();
                        }
                    }
                }
            }
        }
    }
}
