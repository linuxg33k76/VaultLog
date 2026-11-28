import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1220
    height: 780
    minimumWidth: 820
    minimumHeight: 540
    visible: true
    title: "MyJournal"
    color: theme.background

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property string workspaceMode: "editor" // "editor", "map"
    property string viewMode: "split" // "edit", "split", "preview"
    property bool creatingJournal: false
    property bool addingTag: false
    property bool confirmDelete: false
    readonly property bool isTypingInTextInput:
        activeFocusItem instanceof TextEdit || activeFocusItem instanceof TextInput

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
            if (bodyEditor.text !== backend.selectedBody)
                bodyEditor.text = backend.selectedBody;
        }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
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
                                    onClicked: {
                                        win.creatingJournal = !win.creatingJournal;
                                        if (win.creatingJournal) newJournalField.forceActiveFocus();
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                visible: win.creatingJournal
                                spacing: 4
                                TextField {
                                    id: newJournalField
                                    Layout.fillWidth: true
                                    placeholderText: qsTr("Journal name...")
                                    font.pixelSize: 12
                                    onAccepted: {
                                        if (backend.createJournal(text)) {
                                            text = "";
                                            win.creatingJournal = false;
                                        }
                                    }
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
                                    Layout.fillWidth: true
                                    height: 28
                                    radius: Math.min(6, Math.max(theme.radius, 3))
                                    color: backend.activeJournal === modelData ? theme.surfaceElevated : "transparent"

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 8
                                        anchors.rightMargin: 8
                                        Text {
                                            Layout.fillWidth: true
                                            text: "📓 " + modelData
                                            color: backend.activeJournal === modelData ? theme.accent : theme.foreground
                                            font.pixelSize: 12
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            text: backend.journalCounts[modelData] || 0
                                            color: theme.muted
                                            font.pixelSize: 11
                                        }
                                    }
                                    TapHandler { onTapped: backend.setActiveJournal(modelData) }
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

                            // Location chip
                            Rectangle {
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
                                TapHandler { onTapped: metadataDialog.open() }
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
                                    onTextChanged: {
                                        if (text !== backend.selectedBody)
                                            backend.updateBody(text);
                                    }

                                    Text {
                                        x: 18
                                        y: 18
                                        text: qsTr("Write your thoughts in Markdown... Drop images or PDFs here.")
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

        MetadataDialog { id: metadataDialog }
        SettingsDialog { id: settingsDialog }
        ExportPdfDialog { id: exportPdfDialog }
        ImportExportDialog { id: importExportDialog }
        HelpOverlay { id: helpOverlay }
    }
}
