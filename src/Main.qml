import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1220
    height: 780
    minimumWidth: 360
    minimumHeight: 320
    visible: true
    title: "MyJournal"
    color: theme.background

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property string workspaceMode: "editor" // "editor", "map"
    property string viewMode: "split" // "edit", "split", "preview"
    property bool addingTag: false
    property bool confirmDelete: false
    property var contextIssueItems: []
    readonly property bool isTypingInTextInput:
        activeFocusItem instanceof TextEdit || activeFocusItem instanceof TextInput

    function prepareContextMenu(clickPos) {
        var items = [];
        var issue = backend.issueAtCursor(clickPos);
        if (issue && issue.found) {
            if (issue.kind === "spell") {
                var sugs = issue.suggestions || [];
                for (var i = 0; i < sugs.length; ++i) {
                    items.push({
                        text: qsTr("Replace with \"%1\"").arg(sugs[i]),
                        actionType: "replace",
                        start: issue.start,
                        length: issue.length,
                        value: sugs[i]
                    });
                }
                if (sugs.length === 0) {
                    items.push({
                        text: qsTr("No spelling suggestions for \"%1\"").arg(issue.word),
                        actionType: "noop",
                        start: 0, length: 0, value: ""
                    });
                }
                items.push({
                    text: qsTr("Add \"%1\" to Personal Dictionary").arg(issue.word),
                    actionType: "add_dict",
                    start: 0, length: 0, value: issue.word
                });
                items.push({
                    text: qsTr("Ignore \"%1\" Once").arg(issue.word),
                    actionType: "ignore_once",
                    start: 0, length: 0, value: issue.word
                });
            } else if (issue.kind === "grammar") {
                items.push({
                    text: qsTr("Grammar: %1").arg(issue.message),
                    actionType: "noop",
                    start: 0, length: 0, value: ""
                });
                if (issue.replacement) {
                    items.push({
                        text: qsTr("Fix → \"%1\"").arg(issue.replacement),
                        actionType: "replace",
                        start: issue.start,
                        length: issue.length,
                        value: issue.replacement
                    });
                }
                items.push({
                    text: qsTr("Ignore Grammar Rule (%1)").arg(issue.ruleId),
                    actionType: "ignore_rule",
                    start: 0, length: 0, value: issue.ruleId
                });
            }
        }
        win.contextIssueItems = items;
    }

    function applyMarkdownWrap(prefix, suffix, placeholder) {
        var text = bodyEditor.text;
        var s = bodyEditor.selectionStart;
        var e = bodyEditor.selectionEnd;
        var hasSel = e > s;
        var inner = hasSel ? text.slice(s, e) : placeholder;
        var replaced = prefix + inner + suffix;
        bodyEditor.text = text.slice(0, s) + replaced + text.slice(e);
        backend.updateBody(bodyEditor.text);
        bodyEditor.forceActiveFocus();
        if (hasSel) {
            bodyEditor.cursorPosition = s + replaced.length;
        } else {
            bodyEditor.select(s + prefix.length, s + prefix.length + placeholder.length);
        }
    }

    function toggleMarkdownLinePrefix(prefix) {
        var text = bodyEditor.text;
        var s = bodyEditor.selectionStart;
        var e = bodyEditor.selectionEnd;
        var lineStart = text.lastIndexOf("\n", Math.max(0, s - 1)) + 1;
        var lineEnd = text.indexOf("\n", e);
        if (lineEnd < 0) lineEnd = text.length;

        var block = text.slice(lineStart, lineEnd);
        var lines = block.split("\n");
        var allHavePrefix = true;
        for (var i = 0; i < lines.length; ++i) {
            if (!lines[i].startsWith(prefix)) {
                allHavePrefix = false;
                break;
            }
        }
        for (var j = 0; j < lines.length; ++j) {
            if (allHavePrefix) {
                lines[j] = lines[j].slice(prefix.length);
            } else {
                // Replace existing heading marker when switching heading levels
                if (prefix.startsWith("#"))
                    lines[j] = lines[j].replace(/^#{1,6}\s+/, "");
                lines[j] = prefix + lines[j];
            }
        }
        var updated = lines.join("\n");
        bodyEditor.text = text.slice(0, lineStart) + updated + text.slice(lineEnd);
        backend.updateBody(bodyEditor.text);
        bodyEditor.forceActiveFocus();
        bodyEditor.cursorPosition = lineStart + updated.length;
    }

    function insertMarkdownCodeBlock() {
        var text = bodyEditor.text;
        var s = bodyEditor.selectionStart;
        var e = bodyEditor.selectionEnd;
        var selected = e > s ? text.slice(s, e) : "";
        var lead = (s > 0 && text[s - 1] !== "\n") ? "\n" : "";
        var snippet = lead + "```\n" + selected + "\n```\n";
        bodyEditor.text = text.slice(0, s) + snippet + text.slice(e);
        backend.updateBody(bodyEditor.text);
        bodyEditor.forceActiveFocus();
        bodyEditor.cursorPosition = s + lead.length + 4 + selected.length;
    }

    function insertHorizontalRule() {
        var text = bodyEditor.text;
        var pos = bodyEditor.cursorPosition;
        var lead = (pos > 0 && text[pos - 1] !== "\n") ? "\n" : "";
        var snippet = lead + "\n---\n\n";
        bodyEditor.text = text.slice(0, pos) + snippet + text.slice(pos);
        backend.updateBody(bodyEditor.text);
        bodyEditor.forceActiveFocus();
        bodyEditor.cursorPosition = pos + snippet.length;
    }

    // Keyboard-first shortcuts
    Shortcut { sequence: "Ctrl+N"; context: Qt.ApplicationShortcut; onActivated: { win.workspaceMode = "editor"; backend.newEntry(); bodyEditor.forceActiveFocus() } }
    Shortcut { sequence: "Ctrl+S"; context: Qt.ApplicationShortcut; onActivated: backend.saveCurrentEntry() }
    Shortcut { sequence: "Ctrl+F"; context: Qt.ApplicationShortcut; onActivated: searchField.forceActiveFocus() }
    Shortcut { sequence: "Ctrl+M"; context: Qt.ApplicationShortcut; onActivated: win.workspaceMode = (win.workspaceMode === "map" ? "editor" : "map") }
    Shortcut { sequence: "Ctrl+P"; context: Qt.ApplicationShortcut; onActivated: exportPdfDialog.open() }
    Shortcut { sequence: "Ctrl+,"; context: Qt.ApplicationShortcut; onActivated: settingsDialog.open() }
    Shortcut {
        sequence: "Ctrl+E"
        context: Qt.ApplicationShortcut
        onActivated: {
            if (win.viewMode === "edit") win.viewMode = "split";
            else if (win.viewMode === "split") win.viewMode = "preview";
            else win.viewMode = "edit";
        }
    }
    Shortcut { sequence: "F1"; context: Qt.ApplicationShortcut; onActivated: helpOverlay.visible = !helpOverlay.visible }
    Shortcut { sequence: "?"; enabled: !win.isTypingInTextInput; context: Qt.ApplicationShortcut; onActivated: helpOverlay.visible = !helpOverlay.visible }
    Shortcut { sequence: "Ctrl+Q"; context: Qt.ApplicationShortcut; onActivated: Qt.quit() }
    Shortcut { sequence: "Q"; enabled: !win.isTypingInTextInput; context: Qt.ApplicationShortcut; onActivated: Qt.quit() }
    Shortcut {
        sequences: [StandardKey.Paste]
        enabled: bodyEditor.activeFocus && backend.hasSelection
        context: Qt.ApplicationShortcut
        onActivated: {
            if (!backend.pasteFromClipboard(bodyEditor.cursorPosition))
                bodyEditor.paste();
        }
    }

    Connections {
        target: backend
        function onSelectionChanged() {
            if (titleField.text !== backend.selectedTitle && !titleField.activeFocus)
                titleField.text = backend.selectedTitle;
            if (bodyEditor.text !== backend.selectedBody && !bodyEditor.activeFocus)
                bodyEditor.text = backend.selectedBody;
            win.confirmDelete = false;
        }
        function onInsertMarkdownSnippet(snippet) {
            var prevPos = bodyEditor.cursorPosition;
            if (bodyEditor.text !== backend.selectedBody) {
                bodyEditor.text = backend.selectedBody;
                bodyEditor.cursorPosition = Math.min(bodyEditor.text.length, prevPos + snippet.length);
            }
        }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ScrollView {
            id: mainScroll
            anchors.fill: parent
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AsNeeded
            ScrollBar.vertical.policy: ScrollBar.AsNeeded

            RowLayout {
                id: workspaceRoot
                width: Math.max(mainScroll.width, 1080)
                height: Math.max(mainScroll.height, 520)
                spacing: 0

            // =========================================================
            // PANE 1: LEFT SIDEBAR (Journals, Streaks, Filters, Tags)
            // =========================================================
            Rectangle {
                Layout.preferredWidth: 235
                Layout.fillHeight: true
                color: theme.sidebarBg

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    // Header + New Entry button
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Rectangle {
                            width: 26
                            height: 26
                            radius: Math.min(6, Math.max(theme.radius, 3))
                            color: theme.accent
                            Text {
                                anchors.centerIn: parent
                                text: "M"
                                color: theme.accentForeground
                                font.bold: true
                                font.pixelSize: 14
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "MyJournal"
                            color: theme.foreground
                            font.pixelSize: 16
                            font.bold: true
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 36
                        radius: Math.min(6, Math.max(theme.radius, 3))
                        color: theme.accent

                        Text {
                            anchors.centerIn: parent
                            text: qsTr("+ New Entry")
                            color: theme.accentForeground
                            font.pixelSize: 13
                            font.bold: true
                        }

                        TapHandler {
                            onTapped: {
                                backend.newEntry();
                                bodyEditor.forceActiveFocus();
                            }
                        }
                    }

                    // Streak card
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: streakCol.implicitHeight + 18
                        radius: Math.max(theme.radius, 6)
                        color: theme.surface
                        border.color: theme.border
                        border.width: 1

                        ColumnLayout {
                            id: streakCol
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: "🔥 " + qsTr("%n days", "", backend.currentStreak)
                                    color: theme.foreground
                                    font.pixelSize: 15
                                    font.bold: true
                                }
                                Item { Layout.fillWidth: true }
                                Rectangle {
                                    width: todayLabel.implicitWidth + 10
                                    height: 18
                                    radius: Math.min(4, Math.max(theme.radius, 2))
                                    color: backend.journaledToday ? theme.accent : theme.surfaceElevated
                                    Text {
                                        id: todayLabel
                                        anchors.centerIn: parent
                                        text: backend.journaledToday ? qsTr("Today ✓") : qsTr("Today")
                                        color: backend.journaledToday ? theme.accentForeground : theme.muted
                                        font.pixelSize: 10
                                        font.bold: true
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: qsTr("Best: %1d").arg(backend.longestStreak)
                                    color: theme.muted
                                    font.pixelSize: 11
                                }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: qsTr("%1 total").arg(backend.totalEntries)
                                    color: theme.muted
                                    font.pixelSize: 11
                                }
                            }
                        }
                    }

                    // Scrollable sidebar nav
                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        contentWidth: availableWidth

                        ColumnLayout {
                            width: parent.width
                            spacing: 4

                            // Quick Views
                            Text {
                                text: qsTr("VIEWS")
                                color: theme.muted
                                font.pixelSize: 10
                                font.bold: true
                                Layout.topMargin: 4
                            }

                            Repeater {
                                model: [
                                    { id: "all", label: qsTr("All Entries") },
                                    { id: "today", label: qsTr("Today") },
                                    { id: "onthisday", label: qsTr("On This Day") },
                                    { id: "media", label: qsTr("With Media") }
                                ]
                                delegate: Rectangle {
                                    Layout.fillWidth: true
                                    height: 28
                                    radius: Math.min(6, Math.max(theme.radius, 3))
                                    color: (win.workspaceMode === "editor" && backend.quickFilter === modelData.id) ? theme.surfaceElevated : "transparent"

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 8
                                        anchors.rightMargin: 8
                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.label
                                            color: (win.workspaceMode === "editor" && backend.quickFilter === modelData.id) ? theme.accent : theme.foreground
                                            font.pixelSize: 12
                                            font.bold: win.workspaceMode === "editor" && backend.quickFilter === modelData.id
                                        }
                                    }
                                    TapHandler {
                                        onTapped: {
                                            win.workspaceMode = "editor";
                                            backend.setQuickFilter(modelData.id);
                                        }
                                    }
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                height: 28
                                radius: Math.min(6, Math.max(theme.radius, 3))
                                color: win.workspaceMode === "map" ? theme.surfaceElevated : "transparent"

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    Text {
                                        Layout.fillWidth: true
                                        text: qsTr("🗺 Map View")
                                        color: win.workspaceMode === "map" ? theme.accent : theme.foreground
                                        font.pixelSize: 12
                                        font.bold: win.workspaceMode === "map"
                                    }
                                    Text {
                                        text: backend.mapEntries.length
                                        color: theme.muted
                                        font.pixelSize: 11
                                    }
                                }
                                TapHandler { onTapped: win.workspaceMode = "map" }
                            }

                            // Journals
                            RowLayout {
                                Layout.fillWidth: true
                                Layout.topMargin: 10
                                Text {
                                    Layout.fillWidth: true
                                    text: qsTr("JOURNALS")
                                    color: theme.muted
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                                ToolButton {
                                    implicitWidth: 22
                                    implicitHeight: 22
                                    text: "+"
                                    font.bold: true
                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Create New Journal")
                                    onClicked: journalDialog.openCreate()
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                height: 28
                                radius: Math.min(6, Math.max(theme.radius, 3))
                                color: backend.activeJournal === "" ? theme.surfaceElevated : "transparent"

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    Text {
                                        Layout.fillWidth: true
                                        text: qsTr("All Journals")
                                        color: backend.activeJournal === "" ? theme.accent : theme.foreground
                                        font.pixelSize: 12
                                        font.bold: backend.activeJournal === ""
                                    }
                                }
                                TapHandler { onTapped: backend.setActiveJournal("") }
                            }

                            Repeater {
                                model: backend.journals
                                delegate: Rectangle {
                                    id: journalRow
                                    required property string modelData
                                    Layout.fillWidth: true
                                    height: 28
                                    radius: Math.min(6, Math.max(theme.radius, 3))
                                    color: backend.activeJournal === modelData ? theme.surfaceElevated : "transparent"

                                    HoverHandler { id: journalHover }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 8
                                        anchors.rightMargin: 6
                                        spacing: 4

                                        Text {
                                            Layout.fillWidth: true
                                            text: (backend.journalIcons[journalRow.modelData] || "📓") + " " + journalRow.modelData
                                            color: backend.activeJournal === journalRow.modelData ? theme.accent : theme.foreground
                                            font.pixelSize: 12
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            text: "✎"
                                            color: theme.muted
                                            font.pixelSize: 11
                                            visible: journalHover.hovered
                                            TapHandler { onTapped: journalDialog.openEditIcon(journalRow.modelData) }
                                        }
                                        Text {
                                            text: backend.journalCounts[journalRow.modelData] || 0
                                            color: theme.muted
                                            font.pixelSize: 11
                                        }
                                    }
                                    TapHandler { onTapped: backend.setActiveJournal(journalRow.modelData) }
                                    TapHandler {
                                        acceptedButtons: Qt.RightButton
                                        onTapped: journalDialog.openEditIcon(journalRow.modelData)
                                    }
                                }
                            }

                            // Tags
                            RowLayout {
                                Layout.fillWidth: true
                                Layout.topMargin: 10
                                visible: backend.allTags.length > 0
                                Text {
                                    Layout.fillWidth: true
                                    text: qsTr("TAGS")
                                    color: theme.muted
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                                Text {
                                    text: qsTr("clear")
                                    color: theme.accent
                                    font.pixelSize: 10
                                    visible: backend.tagFilter !== ""
                                    TapHandler { onTapped: backend.setTagFilter("") }
                                }
                            }

                            Repeater {
                                model: backend.allTags
                                delegate: Rectangle {
                                    Layout.fillWidth: true
                                    height: 25
                                    radius: Math.min(5, Math.max(theme.radius, 2))
                                    color: backend.tagFilter === modelData.name ? theme.surfaceElevated : "transparent"

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 8
                                        anchors.rightMargin: 8
                                        Text {
                                            Layout.fillWidth: true
                                            text: "#" + modelData.name
                                            color: backend.tagFilter === modelData.name ? theme.accent : theme.foreground
                                            font.pixelSize: 12
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            text: modelData.count
                                            color: theme.muted
                                            font.pixelSize: 11
                                        }
                                    }
                                    TapHandler { onTapped: backend.setTagFilter(modelData.name) }
                                }
                            }
                        }
                    }

                    // Sidebar Footer
                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Button {
                            Layout.fillWidth: true
                            flat: true
                            text: qsTr("PDF")
                            font.pixelSize: 11
                            onClicked: exportPdfDialog.open()
                        }

                        Button {
                            Layout.fillWidth: true
                            flat: true
                            text: qsTr("Import/Export")
                            font.pixelSize: 11
                            onClicked: importExportDialog.open()
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Button {
                            Layout.fillWidth: true
                            flat: true
                            text: qsTr("Settings")
                            font.pixelSize: 12
                            onClicked: settingsDialog.open()
                        }

                        Button {
                            flat: true
                            text: "?"
                            font.pixelSize: 12
                            onClicked: helpOverlay.visible = true
                        }
                    }
                }
            }

            Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: theme.border }

            // =========================================================
            // PANE 2: MIDDLE TIMELINE LIST
            // =========================================================
            Rectangle {
                Layout.preferredWidth: 315
                Layout.fillHeight: true
                color: theme.background

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    // Search bar
                    Item {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 56

                        TextField {
                            id: searchField
                            anchors.fill: parent
                            anchors.margins: 10
                            placeholderText: qsTr("Search entries, #tags, weather...")
                            text: backend.searchQuery
                            onTextChanged: backend.setSearchQuery(text)
                            font.pixelSize: 12
                        }
                    }

                    // Active filter summary
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 28
                        color: theme.surface
                        visible: backend.tagFilter !== "" || backend.quickFilter !== "all" || backend.activeJournal !== ""

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            Text {
                                Layout.fillWidth: true
                                text: {
                                    var parts = [];
                                    if (backend.activeJournal !== "") parts.push(backend.activeJournal);
                                    if (backend.quickFilter !== "all") parts.push(backend.quickFilter);
                                    if (backend.tagFilter !== "") parts.push("#" + backend.tagFilter);
                                    return qsTr("Filtered: %1 (%2)").arg(parts.join(" · ")).arg(backend.entries.length);
                                }
                                color: theme.muted
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

                    ListView {
                        id: entryList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        model: backend.entries
                        boundsBehavior: Flickable.StopAtBounds

                        delegate: EntryCard {
                            width: entryList.width
                            selected: (modelData ? modelData.id : "") === backend.selectedId
                            onClicked: {
                                if (modelData) {
                                    backend.selectEntry(modelData.id);
                                    win.workspaceMode = "editor";
                                }
                            }
                        }

                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        ColumnLayout {
                            anchors.centerIn: parent
                            width: parent.width - 40
                            spacing: 10
                            visible: entryList.count === 0

                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: "📓"
                                font.pixelSize: 32
                            }
                            Text {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                text: qsTr("No matching entries yet.\nPress Ctrl+N to write your first reflection.")
                                color: theme.muted
                                font.pixelSize: 12
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }
            }

            Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: theme.border }

            // =========================================================
            // PANE 3: ENTRY EDITOR / PREVIEW / MAP WORKSPACE
            // =========================================================
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: theme.background

                MapView {
                    anchors.fill: parent
                    visible: win.workspaceMode === "map"
                    onOpenEntryRequested: function(entryId) {
                        backend.selectEntry(entryId);
                        win.workspaceMode = "editor";
                    }
                }

                // Empty state when no entry is selected
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 12
                    visible: win.workspaceMode === "editor" && !backend.hasSelection

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Start Today's Page")
                        color: theme.foreground
                        font.pixelSize: 22
                        font.bold: true
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Entries are saved as clean Markdown files in %1").arg(backend.dataRoot)
                        color: theme.muted
                        font.pixelSize: 12
                    }
                    Button {
                        Layout.alignment: Qt.AlignHCenter
                        highlighted: true
                        text: qsTr("Create New Entry")
                        onClicked: {
                            backend.newEntry();
                            bodyEditor.forceActiveFocus();
                        }
                    }
                }

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0
                    visible: win.workspaceMode === "editor" && backend.hasSelection

                    // Top Metadata Bar
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 50
                        color: theme.surface

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 6

                            // Date / Time chip
                            Rectangle {
                                Layout.preferredHeight: 28
                                Layout.preferredWidth: dateChipText.implicitWidth + 14
                                radius: Math.min(4, Math.max(theme.radius, 2))
                                color: theme.surfaceElevated

                                Text {
                                    id: dateChipText
                                    anchors.centerIn: parent
                                    text: "📅 " + backend.selectedDateInput + "  " + backend.selectedTimeInput
                                    color: theme.foreground
                                    font.pixelSize: 11
                                }
                                TapHandler { onTapped: metadataDialog.open() }
                            }

                            // Moon Phase chip
                            Rectangle {
                                Layout.preferredHeight: 28
                                Layout.preferredWidth: moonChipText.implicitWidth + 14
                                radius: Math.min(4, Math.max(theme.radius, 2))
                                color: theme.surfaceElevated

                                Text {
                                    id: moonChipText
                                    anchors.centerIn: parent
                                    text: backend.selectedMoonEmoji + " " + backend.selectedMoonPhase
                                    color: theme.foreground
                                    font.pixelSize: 11
                                }
                                TapHandler { onTapped: metadataDialog.open() }
                            }

                            // Weather chip
                            Rectangle {
                                Layout.preferredHeight: 28
                                Layout.preferredWidth: Math.min(118, weatherChipText.implicitWidth + 12)
                                Layout.minimumWidth: 55
                                Layout.maximumWidth: 118
                                radius: Math.min(4, Math.max(theme.radius, 2))
                                color: theme.surfaceElevated

                                Text {
                                    id: weatherChipText
                                    anchors.fill: parent
                                    anchors.leftMargin: 6
                                    anchors.rightMargin: 6
                                    verticalAlignment: Text.AlignVCenter
                                    text: backend.selectedWeather !== "" ? backend.selectedWeather : qsTr("+ Weather")
                                    color: backend.selectedWeather !== "" ? theme.foreground : theme.muted
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                }
                                TapHandler {
                                    onTapped: {
                                        if (backend.selectedWeather === "")
                                            backend.fetchWeatherForEntry();
                                        else
                                            metadataDialog.open();
                                    }
                                }
                            }

                            // Location chip with quick favorites menu
                            Rectangle {
                                id: locChip
                                Layout.fillWidth: true
                                Layout.preferredWidth: Math.min(130, locChipText.implicitWidth + 12)
                                Layout.minimumWidth: 55
                                Layout.maximumWidth: 130
                                Layout.preferredHeight: 28
                                radius: Math.min(4, Math.max(theme.radius, 2))
                                color: theme.surfaceElevated

                                Text {
                                    id: locChipText
                                    anchors.fill: parent
                                    anchors.leftMargin: 6
                                    anchors.rightMargin: 6
                                    verticalAlignment: Text.AlignVCenter
                                    text: backend.selectedLocation !== "" ? ("📍 " + backend.selectedLocation) : qsTr("+ Location")
                                    color: backend.selectedLocation !== "" ? theme.foreground : theme.muted
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                }
                                TapHandler { onTapped: locationQuickMenu.popup(locChip, 0, locChip.height + 4) }

                                Menu {
                                    id: locationQuickMenu
                                    Material.theme: theme.isDark ? Material.Dark : Material.Light
                                    Material.accent: theme.accent

                                    Instantiator {
                                        model: backend.favoriteLocations
                                        delegate: MenuItem {
                                            required property int index
                                            required property var modelData
                                            text: "★ " + modelData.label
                                            onTriggered: backend.applyFavoriteLocation(index)
                                        }
                                        onObjectAdded: function(index, object) { locationQuickMenu.insertItem(index, object) }
                                        onObjectRemoved: function(index, object) { locationQuickMenu.removeItem(object) }
                                    }

                                    MenuSeparator { visible: backend.favoriteLocations.length > 0 }

                                    MenuItem {
                                        text: qsTr("📍 Detect Current Location")
                                        onTriggered: backend.detectLocationForEntry()
                                    }
                                    MenuItem {
                                        text: qsTr("★ Save Current as Favorite")
                                        enabled: backend.selectedLocation !== ""
                                        onTriggered: backend.addFavoriteLocation(
                                            backend.selectedLocation, backend.selectedLatitude, backend.selectedLongitude)
                                    }
                                    MenuItem {
                                        text: qsTr("✎ Edit / Search Location...")
                                        onTriggered: metadataDialog.open()
                                    }
                                }
                            }

                            Item { Layout.fillWidth: true }

                            // View Mode Switcher
                            Row {
                                spacing: 3
                                Repeater {
                                    model: [
                                        { id: "edit", label: qsTr("Edit") },
                                        { id: "split", label: qsTr("Split") },
                                        { id: "preview", label: qsTr("Preview") }
                                    ]
                                    delegate: Rectangle {
                                        width: modeLbl.implicitWidth + 14
                                        height: 28
                                        radius: Math.min(4, Math.max(theme.radius, 2))
                                        color: win.viewMode === modelData.id ? theme.accent : theme.surfaceElevated

                                        Text {
                                            id: modeLbl
                                            anchors.centerIn: parent
                                            text: modelData.label
                                            color: win.viewMode === modelData.id ? theme.accentForeground : theme.foreground
                                            font.pixelSize: 11
                                            font.bold: win.viewMode === modelData.id
                                        }
                                        TapHandler { onTapped: win.viewMode = modelData.id }
                                    }
                                }
                            }

                            Rectangle {
                                width: 28
                                height: 28
                                radius: Math.min(4, Math.max(theme.radius, 2))
                                color: theme.surfaceElevated
                                Text { anchors.centerIn: parent; text: "🖼"; font.pixelSize: 13 }
                                TapHandler { onTapped: backend.attachImageDialog() }
                            }

                            Rectangle {
                                width: 28
                                height: 28
                                radius: Math.min(4, Math.max(theme.radius, 2))
                                color: theme.surfaceElevated
                                Text { anchors.centerIn: parent; text: "📎"; font.pixelSize: 13 }
                                TapHandler { onTapped: backend.attachPdfDialog() }
                            }

                            Rectangle {
                                width: win.confirmDelete ? delTxt.implicitWidth + 12 : 28
                                height: 28
                                radius: Math.min(4, Math.max(theme.radius, 2))
                                color: win.confirmDelete ? "#d85a4e" : theme.surfaceElevated
                                Text {
                                    id: delTxt
                                    anchors.centerIn: parent
                                    text: win.confirmDelete ? qsTr("Delete?") : "🗑"
                                    color: win.confirmDelete ? "white" : theme.foreground
                                    font.pixelSize: 12
                                }
                                TapHandler {
                                    onTapped: {
                                        if (!win.confirmDelete) {
                                            win.confirmDelete = true;
                                        } else {
                                            backend.deleteCurrentEntry();
                                            win.confirmDelete = false;
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

                    // Title + Tags Header
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.margins: 16
                        Layout.bottomMargin: 8
                        spacing: 8

                        Item {
                            Layout.fillWidth: true
                            Layout.preferredHeight: Math.max(30, titleField.contentHeight + 4)

                            TextInput {
                                id: titleField
                                anchors.fill: parent
                                text: backend.selectedTitle
                                font.pixelSize: 21
                                font.bold: true
                                color: theme.foreground
                                selectionColor: theme.accent
                                selectedTextColor: theme.accentForeground
                                verticalAlignment: TextInput.AlignVCenter
                                clip: true
                                onTextEdited: backend.updateTitle(text)
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: qsTr("Entry title...")
                                color: theme.muted
                                font.pixelSize: 21
                                font.bold: true
                                visible: titleField.text === ""
                            }
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: 6

                            Repeater {
                                model: backend.selectedTags
                                delegate: Rectangle {
                                    width: tagRow.implicitWidth + 14
                                    height: 24
                                    radius: Math.min(4, Math.max(theme.radius, 2))
                                    color: theme.surfaceElevated

                                    RowLayout {
                                        id: tagRow
                                        anchors.centerIn: parent
                                        spacing: 6
                                        Text {
                                            text: "#" + modelData
                                            color: theme.accent
                                            font.pixelSize: 11
                                        }
                                        Text {
                                            text: "×"
                                            color: theme.muted
                                            font.pixelSize: 12
                                            TapHandler { onTapped: backend.removeTag(modelData) }
                                        }
                                    }
                                }
                            }

                            Rectangle {
                                width: 96
                                height: 24
                                radius: Math.min(4, Math.max(theme.radius, 2))
                                color: "transparent"
                                border.color: theme.border
                                border.width: 1

                                TextInput {
                                    id: newTagField
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    verticalAlignment: TextInput.AlignVCenter
                                    font.pixelSize: 11
                                    color: theme.foreground
                                    selectionColor: theme.accent
                                    selectedTextColor: theme.accentForeground
                                    clip: true
                                    onAccepted: {
                                        backend.addTag(text);
                                        text = "";
                                    }
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.leftMargin: 8
                                    text: qsTr("+ tag")
                                    color: theme.muted
                                    font.pixelSize: 11
                                    visible: newTagField.text === ""
                                }
                            }
                        }

                        // Assets strip (thumbnails + PDFs)
                        Flow {
                            Layout.fillWidth: true
                            spacing: 8
                            visible: backend.selectedAssets.length > 0

                            Repeater {
                                model: backend.selectedAssets
                                delegate: Rectangle {
                                    width: modelData.isPdf ? pdfRow.implicitWidth + 16 : 76
                                    height: modelData.isPdf ? 28 : 56
                                    radius: Math.min(6, Math.max(theme.radius, 3))
                                    color: theme.surfaceElevated
                                    border.color: theme.border
                                    border.width: 1
                                    clip: true

                                    Image {
                                        anchors.fill: parent
                                        visible: !modelData.isPdf
                                        source: modelData.fileUrl
                                        fillMode: Image.PreserveAspectCrop
                                        asynchronous: true
                                    }

                                    RowLayout {
                                        id: pdfRow
                                        anchors.centerIn: parent
                                        visible: modelData.isPdf
                                        spacing: 4
                                        Text {
                                            text: "📄 " + modelData.fileName
                                            color: theme.foreground
                                            font.pixelSize: 11
                                        }
                                    }

                                    TapHandler { onTapped: backend.openAsset(modelData.relativePath) }
                                }
                            }
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

                    // Main Editor / Split / Preview Workspace with Drag & Drop
                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        DropArea {
                            anchors.fill: parent
                            onDropped: function(drop) {
                                if (drop.hasUrls) {
                                    for (var i = 0; i < drop.urls.length; ++i)
                                        backend.attachFileFromPath(drop.urls[i].toString());
                                }
                            }
                        }

                        RowLayout {
                            anchors.fill: parent
                            spacing: 0

                            ScrollView {
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                Layout.fillHeight: true
                                visible: win.viewMode === "edit" || win.viewMode === "split"
                                clip: true
                                contentWidth: availableWidth

                                TextArea {
                                    id: bodyEditor
                                    width: parent.width
                                    text: backend.selectedBody
                                    wrapMode: TextEdit.Wrap
                                    color: theme.foreground
                                    selectionColor: theme.accent
                                    selectedTextColor: theme.accentForeground
                                    font.pixelSize: 14
                                    padding: 18
                                    background: null
                                    Component.onCompleted: backend.attachHighlighter(bodyEditor.textDocument)

                                    onTextChanged: {
                                        if (text !== backend.selectedBody)
                                            backend.updateBody(text);
                                    }

                                    TapHandler {
                                        acceptedButtons: Qt.RightButton
                                        onTapped: function(eventPoint) {
                                            var clickIdx = bodyEditor.positionAt(eventPoint.position.x, eventPoint.position.y);
                                            if (bodyEditor.selectedText.length === 0 && clickIdx >= 0)
                                                bodyEditor.cursorPosition = clickIdx;
                                            win.prepareContextMenu(clickIdx >= 0 ? clickIdx : bodyEditor.cursorPosition);
                                            editorContextMenu.popup();
                                        }
                                    }

                                    Menu {
                                        id: editorContextMenu
                                        Material.theme: theme.isDark ? Material.Dark : Material.Light
                                        Material.accent: theme.accent

                                        Instantiator {
                                            model: win.contextIssueItems
                                            delegate: MenuItem {
                                                required property var modelData
                                                text: modelData.text
                                                enabled: modelData.actionType !== "noop"
                                                onTriggered: {
                                                    if (modelData.actionType === "replace")
                                                        backend.applyTextReplacement(modelData.start, modelData.length, modelData.value);
                                                    else if (modelData.actionType === "add_dict")
                                                        backend.addWordToPersonalDictionary(modelData.value);
                                                    else if (modelData.actionType === "ignore_once")
                                                        backend.ignoreWordForSession(modelData.value);
                                                    else if (modelData.actionType === "ignore_rule")
                                                        backend.ignoreGrammarRule(modelData.value);
                                                }
                                            }
                                            onObjectAdded: function(index, object) { editorContextMenu.insertItem(index, object) }
                                            onObjectRemoved: function(index, object) { editorContextMenu.removeItem(object) }
                                        }

                                        MenuSeparator {
                                            visible: win.contextIssueItems.length > 0
                                            height: visible ? implicitHeight : 0
                                        }

                                        MenuItem { text: qsTr("Heading 1 (#)"); onTriggered: win.toggleMarkdownLinePrefix("# ") }
                                        MenuItem { text: qsTr("Heading 2 (##)"); onTriggered: win.toggleMarkdownLinePrefix("## ") }
                                        MenuItem { text: qsTr("Heading 3 (###)"); onTriggered: win.toggleMarkdownLinePrefix("### ") }
                                        MenuSeparator { }
                                        MenuItem { text: qsTr("Bold"); onTriggered: win.applyMarkdownWrap("**", "**", qsTr("bold text")) }
                                        MenuItem { text: qsTr("Italic"); onTriggered: win.applyMarkdownWrap("*", "*", qsTr("italic text")) }
                                        MenuItem { text: qsTr("Underline"); onTriggered: win.applyMarkdownWrap("<u>", "</u>", qsTr("underlined")) }
                                        MenuItem { text: qsTr("Strikethrough"); onTriggered: win.applyMarkdownWrap("~~", "~~", qsTr("strikethrough")) }
                                        MenuSeparator { }
                                        MenuItem { text: qsTr("Blockquote (>)"); onTriggered: win.toggleMarkdownLinePrefix("> ") }
                                        MenuItem { text: qsTr("Inline Code (`)"); onTriggered: win.applyMarkdownWrap("`", "`", qsTr("code")) }
                                        MenuItem { text: qsTr("Code Block (```)"); onTriggered: win.insertMarkdownCodeBlock() }
                                        MenuItem { text: qsTr("Bullet List (-)"); onTriggered: win.toggleMarkdownLinePrefix("- ") }
                                        MenuItem { text: qsTr("Numbered List (1.)"); onTriggered: win.toggleMarkdownLinePrefix("1. ") }
                                        MenuItem { text: qsTr("Checklist (- [ ])"); onTriggered: win.toggleMarkdownLinePrefix("- [ ] ") }
                                        MenuItem { text: qsTr("Horizontal Rule (---)"); onTriggered: win.insertHorizontalRule() }
                                        MenuSeparator { }
                                        MenuItem {
                                            text: qsTr("Cut")
                                            enabled: bodyEditor.selectedText.length > 0
                                            onTriggered: bodyEditor.cut()
                                        }
                                        MenuItem {
                                            text: qsTr("Copy")
                                            enabled: bodyEditor.selectedText.length > 0
                                            onTriggered: bodyEditor.copy()
                                        }
                                        MenuItem {
                                            text: qsTr("Paste (Text / Image)")
                                            onTriggered: {
                                                if (!backend.pasteFromClipboard(bodyEditor.cursorPosition))
                                                    bodyEditor.paste();
                                            }
                                        }
                                        MenuItem {
                                            text: qsTr("Select All")
                                            enabled: bodyEditor.text.length > 0
                                            onTriggered: bodyEditor.selectAll()
                                        }
                                    }

                                    Text {
                                        x: 18
                                        y: 18
                                        text: qsTr("Write your thoughts in Markdown... Right-click to format or Ctrl+V to paste images.")
                                        color: theme.muted
                                        font.pixelSize: 14
                                        visible: bodyEditor.text === ""
                                    }
                                }
                            }

                            Rectangle {
                                Layout.preferredWidth: 1
                                Layout.fillHeight: true
                                color: theme.border
                                visible: win.viewMode === "split"
                            }

                            ScrollView {
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                Layout.fillHeight: true
                                visible: win.viewMode === "preview" || win.viewMode === "split"
                                clip: true
                                contentWidth: availableWidth

                                TextArea {
                                    width: parent.width
                                    readOnly: true
                                    textFormat: TextEdit.MarkdownText
                                    text: backend.selectedPreviewMarkdown
                                    wrapMode: TextEdit.Wrap
                                    color: theme.foreground
                                    font.pixelSize: 14
                                    padding: 18
                                    background: null
                                    onLinkActivated: function(link) { Qt.openUrlExternally(link) }
                                }
                            }
                        }
                    }

                    // Bottom Status Bar
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 30
                        color: theme.surface

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 16
                            anchors.rightMargin: 16
                            spacing: 12

                            Text {
                                text: qsTr("%n words", "", backend.selectedWordCount)
                                color: theme.muted
                                font.pixelSize: 11
                            }

                            Text {
                                text: backend.dirty ? qsTr("Unsaved...") : qsTr("Saved")
                                color: backend.dirty ? theme.accent : theme.muted
                                font.pixelSize: 11
                            }

                            Rectangle {
                                width: proofText.implicitWidth + 12
                                height: 20
                                radius: Math.min(4, Math.max(theme.radius, 2))
                                color: theme.surfaceElevated

                                Text {
                                    id: proofText
                                    anchors.centerIn: parent
                                    text: {
                                        if (backend.spellCheckEnabled && !backend.hasSpellDictionary && backend.grammarIssueCount === 0)
                                            return qsTr("⚠ No Dict");
                                        var total = backend.spellIssueCount + backend.grammarIssueCount;
                                        if (total === 0)
                                            return qsTr("✓ Proofread OK");
                                        return qsTr("✎ %1 spell · %2 grammar")
                                            .arg(backend.spellIssueCount)
                                            .arg(backend.grammarIssueCount);
                                    }
                                    color: (backend.spellIssueCount + backend.grammarIssueCount) > 0
                                           ? theme.accent : theme.muted
                                    font.pixelSize: 11
                                }
                                TapHandler { onTapped: proofreadDialog.open() }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: backend.statusMessage
                                color: theme.muted
                                font.pixelSize: 11
                                elide: Text.ElideMiddle
                            }

                            Text {
                                text: backend.selectedId
                                color: theme.muted
                                font.pixelSize: 10
                            }
                        }
                    }
                }
            }
            }
        }

        MetadataDialog { id: metadataDialog }
        JournalDialog { id: journalDialog }
        ProofreadDialog {
            id: proofreadDialog
            onJumpToRange: function(start, length) {
                proofreadDialog.close();
                if (win.viewMode === "preview") win.viewMode = "split";
                bodyEditor.forceActiveFocus();
                bodyEditor.select(start, start + length);
            }
        }
        SettingsDialog { id: settingsDialog }
        ExportPdfDialog { id: exportPdfDialog }
        ImportExportDialog { id: importExportDialog }
        HelpOverlay { id: helpOverlay }
    }
}
