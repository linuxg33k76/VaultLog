import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import VaultLog 1.0

ApplicationWindow {
    id: win
    width: 1220
    height: 780
    minimumWidth: 360
    minimumHeight: 320
    visible: true
    title: "VaultLog"
    color: (theme.leatherEnabled || theme.isHolotape) ? Qt.darker(theme.leatherDark, 1.35) : theme.background

    property bool windowSizeInitialized: false
    Component.onCompleted: {
        win.width = backend.windowWidth;
        win.height = backend.windowHeight;
        Qt.callLater(function() { win.windowSizeInitialized = true; });
    }

    onWidthChanged: if (windowSizeInitialized) winSizeSaveTimer.restart()
    onHeightChanged: if (windowSizeInitialized) winSizeSaveTimer.restart()

    Timer {
        id: winSizeSaveTimer
        interval: 400
        repeat: false
        onTriggered: {
            if (win.windowSizeInitialized && win.visibility === Window.Windowed)
                backend.saveWindowSize(Math.round(win.width), Math.round(win.height));
        }
    }

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: Math.max(theme.radius, 8)

    component FastWheelHandler: WheelHandler {
        property Flickable targetFlickable: null
        target: null
        orientation: Qt.Vertical
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        blocking: true
        onWheel: function(event) {
            if (!targetFlickable)
                return;
            var maxY = Math.max(0, targetFlickable.contentHeight - targetFlickable.height);
            if (maxY <= 0)
                return;
            var dy = (event.pixelDelta && event.pixelDelta.y !== 0)
                     ? event.pixelDelta.y * backend.scrollSpeed
                     : (event.angleDelta.y / 120.0) * 60.0 * backend.scrollSpeed;
            if (dy === 0)
                return;
            targetFlickable.cancelFlick();
            targetFlickable.contentY = Math.max(0, Math.min(maxY, targetFlickable.contentY - dy));
            event.accepted = true;
        }
    }

    component JournalScrollBar: Item {
        id: sb
        property Flickable targetFlickable: null
        property int orientation: Qt.Vertical
        readonly property bool isVertical: orientation === Qt.Vertical
        readonly property real ratio: !targetFlickable ? 1.0 : Math.min(1.0, Math.max(0.08,
            isVertical ? targetFlickable.visibleArea.heightRatio : targetFlickable.visibleArea.widthRatio))
        readonly property real posRatio: !targetFlickable ? 0.0 : Math.max(0.0,
            isVertical ? targetFlickable.visibleArea.yPosition : targetFlickable.visibleArea.xPosition)
        readonly property real trackSpan: isVertical ? height : width
        readonly property real thumbSpan: Math.max(24, ratio * trackSpan)
        readonly property real maxThumbOffset: Math.max(0, trackSpan - thumbSpan)
        readonly property real thumbOffset: {
            var denom = Math.max(0.0001, 1.0 - ratio);
            return Math.min(maxThumbOffset, Math.max(0, (posRatio / denom) * maxThumbOffset));
        }

        implicitWidth: isVertical ? 10 : 40
        implicitHeight: isVertical ? 40 : 10
        visible: targetFlickable !== null && (isVertical
                 ? targetFlickable.contentHeight > targetFlickable.height + 1
                 : targetFlickable.contentWidth > targetFlickable.width + 1)
        z: 20

        Rectangle {
            id: thumb
            x: sb.isVertical ? 2 : sb.thumbOffset
            y: sb.isVertical ? sb.thumbOffset : 2
            width: sb.isVertical ? 6 : sb.thumbSpan
            height: sb.isVertical ? sb.thumbSpan : 6
            radius: 3
            color: barMouse.pressed ? theme.accent : (barMouse.containsMouse ? theme.foreground : theme.muted)
            opacity: barMouse.pressed || barMouse.containsMouse ? 0.9 : 0.55
        }

        MouseArea {
            id: barMouse
            anchors.fill: parent
            hoverEnabled: true
            preventStealing: true
            property real dragStartMouse: 0
            property real dragStartScroll: 0
            property bool draggingThumb: false

            onPressed: function(mouse) {
                if (!sb.targetFlickable)
                    return;
                var clickPos = sb.isVertical ? mouse.y : mouse.x;
                if (clickPos >= sb.thumbOffset && clickPos <= sb.thumbOffset + sb.thumbSpan) {
                    draggingThumb = true;
                    dragStartMouse = clickPos;
                    dragStartScroll = sb.isVertical ? sb.targetFlickable.contentY : sb.targetFlickable.contentX;
                } else {
                    draggingThumb = false;
                    var frac = sb.maxThumbOffset > 0 ? Math.min(1, Math.max(0, (clickPos - sb.thumbSpan / 2) / sb.maxThumbOffset)) : 0;
                    if (sb.isVertical)
                        sb.targetFlickable.contentY = frac * Math.max(0, sb.targetFlickable.contentHeight - sb.targetFlickable.height);
                    else
                        sb.targetFlickable.contentX = frac * Math.max(0, sb.targetFlickable.contentWidth - sb.targetFlickable.width);
                }
            }
            onPositionChanged: function(mouse) {
                if (!pressed || !draggingThumb || !sb.targetFlickable || sb.maxThumbOffset <= 0)
                    return;
                var delta = (sb.isVertical ? mouse.y : mouse.x) - dragStartMouse;
                if (sb.isVertical) {
                    var maxY = Math.max(0, sb.targetFlickable.contentHeight - sb.targetFlickable.height);
                    sb.targetFlickable.contentY = Math.min(maxY, Math.max(0, dragStartScroll + (delta / sb.maxThumbOffset) * maxY));
                } else {
                    var maxX = Math.max(0, sb.targetFlickable.contentWidth - sb.targetFlickable.width);
                    sb.targetFlickable.contentX = Math.min(maxX, Math.max(0, dragStartScroll + (delta / sb.maxThumbOffset) * maxX));
                }
            }
            onReleased: draggingThumb = false
        }
    }

    property string workspaceMode: "editor" // "editor", "map"
    property string viewMode: backend.viewMode // "edit", "split", "preview"
    readonly property bool isNarrow: win.width < 880
    readonly property bool isMedium: win.width >= 880 && win.width < 1080
    property bool compactShowSidebar: false
    readonly property int maxProseWidth: 760
    property string loadedEntryId: ""
    property bool syncingPreview: false
    property real lastPreviewWidth: 0
    property bool addingTag: false

    function syncPreviewFromBackend(force) {
        if (win.viewMode === "edit")
            return;
        if (previewArea.activeFocus && !force)
            return;
        var availW = win.viewMode === "preview"
                   ? Math.min(previewScroll.width, win.maxProseWidth)
                   : previewScroll.width;
        var w = Math.max(200, Math.floor(availW - 44));
        win.syncingPreview = true;
        previewArea.text = backend.previewHtmlForWidth(w);
        win.lastPreviewWidth = w;
        win.syncingPreview = false;
    }
    property string contextKind: ""
    property string contextTarget: ""
    property string contextTargetTitle: ""
    readonly property bool isTypingInTextInput:
        activeFocusItem instanceof TextEdit || activeFocusItem instanceof TextInput

    function runEditorFormatAction(actionId) {
        if (actionId === "h1") toggleMarkdownLinePrefix("# ");
        else if (actionId === "h2") toggleMarkdownLinePrefix("## ");
        else if (actionId === "h3") toggleMarkdownLinePrefix("### ");
        else if (actionId === "bold") applyMarkdownWrap("**", "**", qsTr("bold text"));
        else if (actionId === "italic") applyMarkdownWrap("*", "*", qsTr("italic text"));
        else if (actionId === "underline") applyMarkdownWrap("<u>", "</u>", qsTr("underlined"));
        else if (actionId === "strike") applyMarkdownWrap("~~", "~~", qsTr("strikethrough"));
        else if (actionId === "quote") toggleMarkdownLinePrefix("> ");
        else if (actionId === "code") applyMarkdownWrap("`", "`", qsTr("code"));
        else if (actionId === "codeblock") insertMarkdownCodeBlock();
        else if (actionId === "ul") toggleMarkdownLinePrefix("- ");
        else if (actionId === "ol") toggleMarkdownLinePrefix("1. ");
        else if (actionId === "check") toggleMarkdownLinePrefix("- [ ] ");
        else if (actionId === "hr") insertHorizontalRule();
    }

    function openJournalContextMenu(journalName, gx, gy) {
        contextKind = "journal";
        contextTarget = journalName;
        compactContextMenu.items = [
            { action: "j_filter", text: qsTr("Open \"%1\"").arg(journalName) },
            { action: "j_new_entry", text: qsTr("+ New Entry in \"%1\"").arg(journalName) },
            { action: "j_icon", text: qsTr("Edit / Rename Journal...") },
            { action: "separator", text: "" },
            { action: "j_pdf", text: qsTr("Export Journal to PDF...") },
            { action: "j_dayone", text: qsTr("Export to DayOne (.zip)...") },
            { action: "separator", text: "" },
            { action: "j_new_journal", text: qsTr("+ Create New Journal...") }
        ];
        compactContextMenu.openAt(gx, gy, win.width, win.height);
    }

    function openEntryContextMenu(entryId, entryTitle, gx, gy) {
        contextKind = "entry";
        contextTarget = entryId;
        contextTargetTitle = entryTitle || "";
        compactContextMenu.items = [
            { action: "e_open", text: qsTr("Open Entry") },
            { action: "e_meta", text: qsTr("Date, Location & Weather...") },
            { action: "e_pdf", text: qsTr("Print / Export to PDF...") },
            { action: "separator", text: "" },
            { action: "e_delete", text: qsTr("Delete Entry"), destructive: true }
        ];
        compactContextMenu.openAt(gx, gy, win.width, win.height);
    }

    function openPreviewContextMenu(gx, gy) {
        contextKind = "preview";
        contextTarget = "";
        compactContextMenu.items = [
            { action: "p_copy", text: qsTr("Copy Selected Text"), enabled: previewArea.selectedText.length > 0 },
            { action: "p_paste", text: qsTr("Paste") },
            { action: "separator", text: "" },
            { action: "p_edit", text: qsTr("Switch to Edit Mode") },
            { action: "p_split", text: qsTr("Switch to Split Mode") },
            { action: "p_proof", text: qsTr("Proofread Entry...") },
            { action: "p_pdf", text: qsTr("Export to PDF...") }
        ];
        compactContextMenu.openAt(gx, gy, win.width, win.height);
    }

    function isPasteKeyEvent(event) {
        return event.matches(StandardKey.Paste)
               || ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_V)
               || ((event.modifiers & Qt.MetaModifier) && event.key === Qt.Key_V)
               || ((event.modifiers & Qt.ShiftModifier) && event.key === Qt.Key_Insert);
    }

    function pasteIntoActivePane() {
        if (!backend.hasSelection)
            return;
        if (previewArea.activeFocus) {
            var maxW = Math.max(200, Math.floor(previewScroll.width - 44));
            if (!backend.pasteIntoRichDocument(previewArea.textDocument, previewArea.cursorPosition, maxW))
                previewArea.paste();
            return;
        }
        if (bodyEditor.activeFocus || win.viewMode === "edit" || win.viewMode === "split") {
            if (!backend.pasteFromClipboard(bodyEditor.cursorPosition))
                bodyEditor.paste();
            return;
        }
        if (win.viewMode === "preview") {
            var pw = Math.max(200, Math.floor(previewScroll.width - 44));
            if (!backend.pasteIntoRichDocument(previewArea.textDocument, previewArea.cursorPosition, pw))
                previewArea.paste();
        }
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
    Shortcut {
        sequence: "Ctrl+S"
        context: Qt.ApplicationShortcut
        onActivated: {
            if (previewEditSyncTimer.running) {
                previewEditSyncTimer.stop();
                backend.updateBodyFromDocument(previewArea.textDocument);
            }
            backend.saveCurrentEntry();
        }
    }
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

    onViewModeChanged: {
        if (previewEditSyncTimer.running) {
            previewEditSyncTimer.stop();
            backend.updateBodyFromDocument(previewArea.textDocument);
        }
        backend.viewMode = viewMode;
        if (viewMode === "preview" || viewMode === "split")
            Qt.callLater(function() { win.syncPreviewFromBackend(true); });
    }

    Connections {
        target: theme
        function onChanged() {
            if (!previewArea.activeFocus)
                win.syncPreviewFromBackend(false);
        }
    }

    Timer {
        id: previewSyncTimer
        interval: 500
        repeat: false
        onTriggered: {
            if (win.viewMode !== "edit" && !previewArea.activeFocus)
                win.syncPreviewFromBackend(false);
        }
    }

    Timer {
        id: previewEditSyncTimer
        interval: 400
        repeat: false
        onTriggered: {
            if (previewArea.activeFocus && !win.syncingPreview)
                backend.updateBodyFromDocument(previewArea.textDocument);
        }
    }

    Connections {
        target: backend
        function onSelectionChanged() {
            previewSyncTimer.stop();
            previewEditSyncTimer.stop();
            var entrySwitched = (win.loadedEntryId !== backend.selectedId);
            if (entrySwitched) {
                win.loadedEntryId = backend.selectedId;
                titleField.text = backend.selectedTitle;
                bodyEditor.text = backend.selectedBody;
                win.syncPreviewFromBackend(true);
                editorScroll.contentY = 0;
                previewScroll.contentY = 0;
                return;
            }
            if (titleField.text !== backend.selectedTitle && !titleField.activeFocus)
                titleField.text = backend.selectedTitle;
            if (bodyEditor.text !== backend.selectedBody && !bodyEditor.activeFocus)
                bodyEditor.text = backend.selectedBody;
            if (!previewArea.activeFocus)
                win.syncPreviewFromBackend(false);
        }
        function onBodyEdited() {
            if (win.viewMode !== "edit" && !previewArea.activeFocus)
                previewSyncTimer.restart();
        }
        function onInsertMarkdownSnippet(snippet) {
            var prevPos = bodyEditor.cursorPosition;
            if (bodyEditor.text !== backend.selectedBody) {
                bodyEditor.text = backend.selectedBody;
                bodyEditor.cursorPosition = Math.min(bodyEditor.text.length, prevPos + snippet.length);
            }
            if (!previewArea.activeFocus)
                win.syncPreviewFromBackend(false);
        }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        Flickable {
            id: mainScroll
            anchors.fill: parent
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: width
            contentHeight: Math.max(height, 480)

            Item {
                id: workspaceRoot
                width: mainScroll.contentWidth
                height: mainScroll.contentHeight

                // Outer stitched leather journal cover frame (or Holotape cassette chassis)
                LeatherSurface {
                    anchors.fill: parent
                    anchors.margins: 2
                    visible: theme.leatherEnabled && !theme.isHolotape
                    baseColor: theme.leatherDark
                    edgeColor: theme.leatherEdge
                    stitchColor: theme.stitchColor
                    cornerRadius: 12
                    stitchInset: 5
                    showGrain: true
                    showStitching: true
                    showBrassCorners: true
                }

                HolotapeSurface {
                    anchors.fill: parent
                    anchors.margins: 2
                    visible: theme.isHolotape
                    baseColor: theme.leatherDark
                    edgeColor: theme.leatherEdge
                    labelColor: theme.accent
                    cornerRadius: 8
                    showLabelStripe: true
                    showScrews: true
                    showRibs: true
                }

                // Inner 3-pane journal spread
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: (theme.leatherEnabled || theme.isHolotape) ? 11 : 0
                    spacing: 0

            // =========================================================
            // PANE 1: LEFT SIDEBAR (Leather Pocket / Holotape Deck)
            // =========================================================
            Item {
                Layout.preferredWidth: win.isNarrow ? 210 : (win.isMedium ? 196 : 232)
                Layout.fillHeight: true
                visible: !win.isNarrow || win.compactShowSidebar

                LeatherSurface {
                    anchors.fill: parent
                    visible: theme.leatherEnabled && !theme.isHolotape
                    baseColor: theme.leatherPocket
                    edgeColor: theme.leatherEdge
                    stitchColor: theme.stitchColor
                    cornerRadius: 8
                    stitchInset: 4
                    showGrain: true
                    showStitching: true
                    showBrassCorners: false
                }

                HolotapeSurface {
                    anchors.fill: parent
                    visible: theme.isHolotape
                    baseColor: theme.leatherPocket
                    edgeColor: theme.leatherEdge
                    labelColor: theme.accent
                    cornerRadius: 6
                    showLabelStripe: false
                    showScrews: true
                    showRibs: true
                }

                Rectangle {
                    anchors.fill: parent
                    visible: !theme.leatherEnabled && !theme.isHolotape
                    color: theme.sidebarBg
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: theme.leatherEnabled ? 13 : 12
                    spacing: 9

                    // Header + Brand badge
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Rectangle {
                            width: 26
                            height: 26
                            radius: theme.leatherEnabled ? 5 : Math.max(theme.radius, 7)
                            color: theme.accent
                            border.width: theme.leatherEnabled ? 1 : 0
                            border.color: theme.brassHighlight
                            Text {
                                anchors.centerIn: parent
                                text: "V"
                                font.family: theme.uiFontFamily
                                color: theme.accentForeground
                                font.bold: true
                                font.pixelSize: 13
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0

                            Text {
                                Layout.fillWidth: true
                                text: (theme.leatherEnabled || theme.isHolotape) ? "VAULTLOG" : "VaultLog"
                                font.family: (theme.leatherEnabled || theme.isHolotape) ? theme.uiFontFamily : ""
                                font.letterSpacing: (theme.leatherEnabled || theme.isHolotape) ? 1.1 : 0
                                color: theme.foreground
                                font.pixelSize: 13
                                font.bold: true
                            }
                            Text {
                                visible: theme.leatherEnabled || theme.isHolotape
                                text: theme.isHolotape ? "HOLOTAPE // DECK-01" : "FIELD FOLIO // LOGBOOK"
                                font.family: theme.uiFontFamily
                                font.letterSpacing: 0.7
                                color: theme.muted
                                font.pixelSize: 10
                            }
                        }
                    }

                    Rectangle {
                        id: newEntryBtn
                        Layout.fillWidth: true
                        Layout.preferredHeight: 32
                        radius: theme.leatherEnabled ? 4 : Math.max(theme.radius, 8)
                        color: newEntryHover.hovered ? theme.accent : (theme.leatherEnabled ? "transparent" : theme.accent)
                        border.width: newEntryBtn.activeFocus ? 2 : (theme.leatherEnabled ? 1 : 0)
                        border.color: theme.accent
                        activeFocusOnTab: true
                        Accessible.role: Accessible.Button
                        Accessible.name: qsTr("New entry")
                        Keys.onReturnPressed: { backend.newEntry(); bodyEditor.forceActiveFocus(); }
                        Keys.onSpacePressed: { backend.newEntry(); bodyEditor.forceActiveFocus(); }

                        HoverHandler { id: newEntryHover }

                        Text {
                            anchors.centerIn: parent
                            text: theme.isHolotape
                                  ? qsTr("[ + REC LOG ]")
                                  : (theme.leatherEnabled ? qsTr("[ + NEW LOG ]") : qsTr("+ New Entry"))
                            font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                            font.letterSpacing: theme.leatherEnabled ? 0.9 : 0
                            color: (newEntryHover.hovered || !theme.leatherEnabled) ? theme.accentForeground : theme.accent
                            font.pixelSize: 12
                            font.bold: true
                        }

                        TapHandler {
                            onTapped: {
                                backend.newEntry();
                                bodyEditor.forceActiveFocus();
                            }
                        }
                    }

                    // Streak card (stamped field dog-tag card)
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: streakCol.implicitHeight + 16
                        radius: theme.leatherEnabled ? 6 : Math.max(theme.radius, 10)
                        color: theme.leatherEnabled ? Qt.rgba(0, 0, 0, 0.28) : theme.surface
                        border.color: theme.leatherEnabled ? theme.leatherEdge : theme.border
                        border.width: 1

                        ColumnLayout {
                            id: streakCol
                            anchors.fill: parent
                            anchors.margins: 9
                            spacing: 5

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: {
                                        var lang = translator.language;
                                        return (theme.leatherEnabled ? "★ " : "🔥 ") + qsTr("%n days", "", backend.currentStreak).toUpperCase();
                                    }
                                    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                    font.letterSpacing: theme.leatherEnabled ? 0.6 : 0
                                    color: theme.foreground
                                    font.pixelSize: 12
                                    font.bold: true
                                }
                                Item { Layout.fillWidth: true }
                                Rectangle {
                                    Layout.preferredWidth: todayLabel.implicitWidth + 10
                                    Layout.preferredHeight: 19
                                    radius: theme.leatherEnabled ? 3 : Math.max(theme.radius, 6)
                                    color: backend.journaledToday ? theme.accent : theme.surfaceElevated
                                    Text {
                                        id: todayLabel
                                        anchors.centerIn: parent
                                        text: backend.journaledToday ? qsTr("TODAY ✓") : qsTr("TODAY")
                                        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                        font.letterSpacing: theme.leatherEnabled ? 0.5 : 0
                                        color: backend.journaledToday ? theme.accentForeground : theme.muted
                                        font.pixelSize: 10
                                        font.bold: true
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: {
                                        var lang = translator.language;
                                        return qsTr("Best: %1d").arg(backend.longestStreak.toLocaleString(Qt.locale(), 'f', 0));
                                    }
                                    color: theme.muted
                                    font.pixelSize: 11
                                }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: {
                                        var lang = translator.language;
                                        return qsTr("%1 total").arg(backend.totalEntries.toLocaleString(Qt.locale(), 'f', 0));
                                    }
                                    color: theme.muted
                                    font.pixelSize: 11
                                }
                            }
                        }
                    }

                    // Scrollable sidebar nav
                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        Flickable {
                            id: sidebarScroll
                            anchors.fill: parent
                            clip: true
                            boundsBehavior: Flickable.StopAtBounds
                            contentWidth: width
                            contentHeight: sidebarCol.implicitHeight

                            ColumnLayout {
                                id: sidebarCol
                                width: sidebarScroll.width - 10
                                spacing: 4

                            // Quick Views
                            Text {
                                text: theme.leatherEnabled ? qsTr("[ VIEWS ]") : qsTr("VIEWS")
                                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                font.letterSpacing: theme.leatherEnabled ? 0.9 : 0
                                color: theme.leatherEnabled ? theme.brass : theme.muted
                                font.pixelSize: 11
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
                                    id: viewNavRow
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 28
                                    height: 28
                                    radius: Math.max(theme.radius, 7)
                                    color: (win.workspaceMode === "editor" && backend.quickFilter === modelData.id)
                                           ? theme.surfaceElevated
                                           : (viewHover.hovered ? theme.surface : "transparent")
                                    border.width: viewNavRow.activeFocus ? 1.5 : 0
                                    border.color: theme.accent
                                    activeFocusOnTab: true
                                    Accessible.role: Accessible.Button
                                    Accessible.name: modelData.label
                                    Keys.onReturnPressed: { win.workspaceMode = "editor"; backend.setQuickFilter(modelData.id); }
                                    Keys.onSpacePressed: { win.workspaceMode = "editor"; backend.setQuickFilter(modelData.id); }

                                    HoverHandler { id: viewHover }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 8
                                        anchors.rightMargin: 8
                                        Text {
                                            Layout.fillWidth: true
                                            text: viewNavRow.modelData.label
                                            color: (win.workspaceMode === "editor" && backend.quickFilter === viewNavRow.modelData.id) ? theme.accent : theme.foreground
                                            font.pixelSize: 12
                                            font.bold: win.workspaceMode === "editor" && backend.quickFilter === viewNavRow.modelData.id
                                        }
                                    }
                                    TapHandler {
                                        onTapped: {
                                            win.workspaceMode = "editor";
                                            backend.setQuickFilter(viewNavRow.modelData.id);
                                        }
                                    }
                                }
                            }

                            Rectangle {
                                id: mapNavRow
                                Layout.fillWidth: true
                                Layout.preferredHeight: 28
                                height: 28
                                radius: Math.max(theme.radius, 7)
                                color: win.workspaceMode === "map"
                                       ? theme.surfaceElevated
                                       : (mapViewHover.hovered ? theme.surface : "transparent")
                                border.width: mapNavRow.activeFocus ? 1.5 : 0
                                border.color: theme.accent
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Map View")
                                Keys.onReturnPressed: win.workspaceMode = "map"
                                Keys.onSpacePressed: win.workspaceMode = "map"

                                HoverHandler { id: mapViewHover }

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
                                    text: theme.leatherEnabled ? qsTr("[ JOURNALS ]") : qsTr("JOURNALS")
                                    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                    font.letterSpacing: theme.leatherEnabled ? 0.9 : 0
                                    color: theme.leatherEnabled ? theme.brass : theme.muted
                                    font.pixelSize: 11
                                    font.bold: true
                                }
                                UiButton {
                                    flat: true
                                    implicitWidth: 26
                                    implicitHeight: 26
                                    leftPadding: 0
                                    rightPadding: 0
                                    text: "+"
                                    font.bold: true
                                    Accessible.name: qsTr("Create New Journal")
                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Create New Journal")
                                    onClicked: journalDialog.openCreate()
                                }
                            }

                            Rectangle {
                                id: allJournalsRow
                                Layout.fillWidth: true
                                Layout.preferredHeight: 28
                                height: 28
                                radius: Math.max(theme.radius, 7)
                                color: backend.activeJournal === ""
                                       ? theme.surfaceElevated
                                       : (allJournalsHover.hovered ? theme.surface : "transparent")
                                border.width: allJournalsRow.activeFocus ? 1.5 : 0
                                border.color: theme.accent
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("All Journals")
                                Keys.onReturnPressed: backend.setActiveJournal("")
                                Keys.onSpacePressed: backend.setActiveJournal("")

                                HoverHandler { id: allJournalsHover }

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
                                    Layout.preferredHeight: 28
                                    height: 28
                                    radius: Math.max(theme.radius, 7)
                                    color: backend.activeJournal === modelData
                                           ? theme.surfaceElevated
                                           : (journalHover.hovered ? theme.surface : "transparent")
                                    border.width: journalRow.activeFocus ? 1.5 : 0
                                    border.color: theme.accent
                                    activeFocusOnTab: true
                                    Accessible.role: Accessible.Button
                                    Accessible.name: journalRow.modelData
                                    Keys.onReturnPressed: backend.setActiveJournal(journalRow.modelData)
                                    Keys.onSpacePressed: backend.setActiveJournal(journalRow.modelData)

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
                                        Rectangle {
                                            Layout.preferredWidth: 24
                                            Layout.preferredHeight: 24
                                            radius: 4
                                            color: editJournalHover.hovered ? theme.surface : "transparent"
                                            visible: journalHover.hovered || journalRow.activeFocus
                                            Accessible.role: Accessible.Button
                                            Accessible.name: qsTr("Edit or rename %1").arg(journalRow.modelData)
                                            ToolTip.visible: editJournalHover.hovered
                                            ToolTip.text: qsTr("Edit / Rename Journal")
                                            HoverHandler { id: editJournalHover }
                                            Text {
                                                anchors.centerIn: parent
                                                text: "✎"
                                                color: theme.muted
                                                font.pixelSize: 11
                                            }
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
                                        onTapped: function(eventPoint) {
                                            var pt = journalRow.mapToItem(null, eventPoint.position.x, eventPoint.position.y);
                                            win.openJournalContextMenu(journalRow.modelData, pt.x, pt.y);
                                        }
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
                                    text: theme.leatherEnabled ? qsTr("[ TAGS ]") : qsTr("TAGS")
                                    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                    font.letterSpacing: theme.leatherEnabled ? 0.9 : 0
                                    color: theme.leatherEnabled ? theme.brass : theme.muted
                                    font.pixelSize: 11
                                    font.bold: true
                                }
                                Text {
                                    text: qsTr("clear")
                                    color: theme.accent
                                    font.pixelSize: 11
                                    visible: backend.tagFilter !== ""
                                    Accessible.role: Accessible.Button
                                    Accessible.name: qsTr("Clear tag filter")
                                    TapHandler { onTapped: backend.setTagFilter("") }
                                }
                            }

                            Repeater {
                                model: backend.allTags
                                delegate: Rectangle {
                                    id: tagFilterRow
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 26
                                    height: 26
                                    radius: Math.max(theme.radius, 7)
                                    color: backend.tagFilter === modelData.name
                                           ? theme.surfaceElevated
                                           : (tagHover.hovered ? theme.surface : "transparent")
                                    border.width: tagFilterRow.activeFocus ? 1.5 : 0
                                    border.color: theme.accent
                                    activeFocusOnTab: true
                                    Accessible.role: Accessible.Button
                                    Accessible.name: "#" + modelData.name
                                    Keys.onReturnPressed: backend.setTagFilter(modelData.name)
                                    Keys.onSpacePressed: backend.setTagFilter(modelData.name)

                                    HoverHandler { id: tagHover }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 8
                                        anchors.rightMargin: 8
                                        Text {
                                            Layout.fillWidth: true
                                            text: "#" + modelData.name
                                            color: backend.tagFilter === modelData.name ? theme.accent : theme.foreground
                                            font.pixelSize: 11
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            text: modelData.count
                                            color: theme.muted
                                            font.pixelSize: 10
                                        }
                                    }
                                    TapHandler { onTapped: backend.setTagFilter(modelData.name) }
                                }
                            }
                            }
                        }

                        JournalScrollBar {
                            targetFlickable: sidebarScroll
                            orientation: Qt.Vertical
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            anchors.right: parent.right
                        }
                    }

                    // Sidebar Footer
                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        UiButton {
                            Layout.fillWidth: true
                            implicitHeight: 27
                            flat: true
                            text: qsTr("PDF")
                            font.pixelSize: 11
                            onClicked: exportPdfDialog.open()
                        }

                        UiButton {
                            Layout.fillWidth: true
                            implicitHeight: 27
                            flat: true
                            text: qsTr("Import/Export")
                            font.pixelSize: 11
                            onClicked: importExportDialog.open()
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        UiButton {
                            Layout.fillWidth: true
                            implicitHeight: 27
                            flat: true
                            text: qsTr("Settings")
                            font.pixelSize: 11
                            onClicked: settingsDialog.open()
                        }

                        UiButton {
                            implicitWidth: 30
                            implicitHeight: 28
                            leftPadding: 0
                            rightPadding: 0
                            flat: true
                            text: "?"
                            font.pixelSize: 12
                            Accessible.name: qsTr("Keyboard shortcuts and help")
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Keyboard Shortcuts (F1 / ?)")
                            onClicked: helpOverlay.visible = true
                        }
                    }
                }
            }

            Rectangle {
                Layout.preferredWidth: theme.leatherEnabled ? 8 : 1
                Layout.fillHeight: true
                visible: !win.isNarrow || win.compactShowSidebar
                color: theme.leatherEnabled ? "transparent" : theme.border
            }

            // =========================================================
            // PANE 2: MIDDLE TIMELINE LIST (Index Page)
            // =========================================================
            Rectangle {
                Layout.preferredWidth: win.isNarrow ? 232 : (win.isMedium ? 248 : 315)
                Layout.fillHeight: true
                visible: !win.isNarrow || !win.compactShowSidebar
                color: theme.pageBg
                radius: theme.leatherEnabled ? 6 : 0
                clip: true

                ScanlineOverlay {
                    anchors.fill: parent
                    active: (theme.leatherEnabled || theme.isHolotape) && !theme.isPaperMode && theme.scanlinesEnabled
                    z: 30
                }

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    // Page header micro-strip
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 26
                        visible: theme.leatherEnabled
                        color: theme.isPaperMode ? Qt.darker(theme.pageBg, 1.04) : Qt.rgba(0, 0, 0, 0.25)

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("[ LOG INDEX // %1 ]").arg(backend.activeJournal !== "" ? backend.activeJournal.toUpperCase() : qsTr("ALL"))
                                font.family: theme.uiFontFamily
                                font.letterSpacing: 0.7
                                color: theme.pageMuted
                                font.pixelSize: 10
                                font.bold: true
                                elide: Text.ElideRight
                            }
                            Rectangle {
                                visible: backend.conflictCount > 0
                                implicitWidth: conflictHdrLbl.implicitWidth + 12
                                implicitHeight: 22
                                radius: 3
                                color: theme.warning
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("View %1 sync conflict").arg(backend.conflictCount)

                                Text {
                                    id: conflictHdrLbl
                                    anchors.centerIn: parent
                                    text: qsTr("⚠ %1 CONFLICT").arg(backend.conflictCount)
                                    font.family: theme.uiFontFamily
                                    color: theme.warningForeground
                                    font.pixelSize: 10
                                    font.bold: true
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: backend.selectNextConflict()
                                }
                            }

                            Text {
                                text: qsTr("%1 REC").arg(backend.entries.length)
                                font.family: theme.uiFontFamily
                                font.letterSpacing: 0.5
                                color: theme.pageAccent
                                font.pixelSize: 10
                                font.bold: true
                            }
                        }
                    }

                    // Search bar
                    Item {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 46

                        UiTextField {
                            id: searchField
                            anchors.fill: parent
                            anchors.margins: 8
                            pageSurfaceStyle: true
                            placeholderText: qsTr("Search entries, #tags, weather...")
                            text: backend.searchQuery
                            onTextChanged: backend.setSearchQuery(text)
                            font.pixelSize: 11
                        }
                    }

                    // Active filter summary
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 26
                        color: theme.pageSurface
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
                                color: theme.pageMuted
                                font.pixelSize: 11
                                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                elide: Text.ElideRight
                            }
                            Rectangle {
                                id: clearFilterBtn
                                Layout.preferredWidth: clearFilterLbl.implicitWidth + 8
                                Layout.preferredHeight: 24
                                radius: theme.leatherEnabled ? 2 : 4
                                color: "transparent"
                                border.width: clearFilterBtn.activeFocus ? 1.5 : 0
                                border.color: theme.pageAccent
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Clear filters")
                                Keys.onReturnPressed: backend.clearAllFilters()
                                Keys.onSpacePressed: backend.clearAllFilters()
                                Text {
                                    id: clearFilterLbl
                                    anchors.centerIn: parent
                                    text: qsTr("clear")
                                    color: theme.pageAccent
                                    font.pixelSize: 11
                                    font.bold: true
                                    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                }
                                TapHandler { onTapped: backend.clearAllFilters() }
                            }
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.pageBorder }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        ListView {
                            id: entryList
                            anchors.fill: parent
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
                                onContextMenuRequested: function(gx, gy) {
                                    if (modelData)
                                        win.openEntryContextMenu(modelData.id, modelData.title, gx, gy);
                                }
                            }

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

                        JournalScrollBar {
                            targetFlickable: entryList
                            orientation: Qt.Vertical
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            anchors.right: parent.right
                        }
                    }
                }
            }

            // Spine binding (or Holotape cassette reel window) between Log Index page & Active Entry page
            SpineBinding {
                Layout.preferredWidth: 22
                Layout.fillHeight: true
                visible: theme.leatherEnabled || theme.isHolotape
                spineStyle: theme.spineStyle
                journaledToday: backend.journaledToday
                z: 4
            }

            Rectangle {
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                visible: !theme.leatherEnabled && !theme.isHolotape
                color: theme.border
            }

            // =========================================================
            // PANE 3: ENTRY EDITOR / PREVIEW / MAP WORKSPACE (Entry Page)
            // =========================================================
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: theme.pageBg
                radius: theme.leatherEnabled ? 6 : 0
                clip: true

                ScanlineOverlay {
                    anchors.fill: parent
                    active: (theme.leatherEnabled || theme.isHolotape) && !theme.isPaperMode && theme.scanlinesEnabled
                    z: 30
                }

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
                        text: theme.leatherEnabled ? qsTr("[ READY TO LOG ]") : qsTr("Start Today's Page")
                        font.family: theme.titleFontFamily
                        font.letterSpacing: theme.leatherEnabled ? 1.0 : 0
                        color: theme.pageInk
                        font.pixelSize: 20
                        font.bold: true
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Entries are saved as clean Markdown files in %1").arg(backend.dataRoot)
                        color: theme.pageMuted
                        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                        font.pixelSize: 11
                    }
                    UiButton {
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

                    // Top Metadata Bar (RobCo Telemetry Plate)
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 46
                        color: theme.leatherEnabled ? theme.leatherPocket : theme.surface
                        border.width: theme.leatherEnabled ? 1 : 0
                        border.color: theme.leatherEdge

                        // Subtle corner rivets on leather telemetry plate
                        Repeater {
                            model: theme.leatherEnabled ? [
                                { rx: 4, ry: 4 }, { rx: -7, ry: 4 },
                                { rx: 4, ry: -7 }, { rx: -7, ry: -7 }
                            ] : []
                            delegate: Rectangle {
                                required property var modelData
                                x: modelData.rx >= 0 ? modelData.rx : parent.width + modelData.rx
                                y: modelData.ry >= 0 ? modelData.ry : parent.height + modelData.ry
                                width: 3
                                height: 3
                                radius: 1.5
                                color: theme.brass
                                opacity: 0.85
                            }
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 6

                            // Compact-width toggle between sidebar (journals/views) and entry list
                            Rectangle {
                                id: compactSidebarBtn
                                Layout.preferredWidth: 28
                                Layout.preferredHeight: 28
                                visible: win.isNarrow
                                radius: theme.leatherEnabled ? 3 : Math.max(theme.radius, 7)
                                color: (compactSidebarHover.hovered || win.compactShowSidebar) ? theme.accent : theme.surfaceElevated
                                border.width: compactSidebarBtn.activeFocus ? 2 : (theme.leatherEnabled ? 1 : 0)
                                border.color: compactSidebarBtn.activeFocus ? theme.accent : theme.leatherEdge
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button
                                Accessible.name: win.compactShowSidebar ? qsTr("Show entry list") : qsTr("Show sidebar")
                                Keys.onReturnPressed: win.compactShowSidebar = !win.compactShowSidebar
                                Keys.onSpacePressed: win.compactShowSidebar = !win.compactShowSidebar
                                HoverHandler { id: compactSidebarHover }
                                ToolTip.visible: compactSidebarHover.hovered
                                ToolTip.text: win.compactShowSidebar ? qsTr("Show Entries") : qsTr("Show Sidebar")
                                Text {
                                    anchors.centerIn: parent
                                    text: "☰"
                                    color: (compactSidebarHover.hovered || win.compactShowSidebar) ? theme.accentForeground : theme.foreground
                                    font.pixelSize: 13
                                }
                                TapHandler { onTapped: win.compactShowSidebar = !win.compactShowSidebar }
                            }

                            // Left group: metadata chips (shrink cleanly without clipping right-hand actions)
                            RowLayout {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                spacing: 5
                                clip: true

                                // Date / Time chip
                                Rectangle {
                                    id: dateChip
                                    Layout.preferredHeight: 26
                                    Layout.preferredWidth: dateChipText.implicitWidth + 12
                                    Layout.minimumWidth: 74
                                    Layout.maximumWidth: dateChipText.implicitWidth + 12
                                    radius: theme.leatherEnabled ? 3 : Math.max(theme.radius, 7)
                                    color: theme.leatherEnabled ? Qt.rgba(0, 0, 0, 0.30) : theme.surfaceElevated
                                    border.width: dateChip.activeFocus ? 2 : (theme.leatherEnabled ? 1 : 0)
                                    border.color: dateChip.activeFocus ? theme.accent : theme.leatherEdge
                                    activeFocusOnTab: true
                                    Accessible.role: Accessible.Button
                                    Accessible.name: qsTr("Entry date and time: %1 %2").arg(backend.selectedDateInput).arg(backend.selectedTimeInput)
                                    Keys.onReturnPressed: metadataDialog.open()
                                    Keys.onSpacePressed: metadataDialog.open()

                                    Text {
                                        id: dateChipText
                                        anchors.fill: parent
                                        anchors.leftMargin: 6
                                        anchors.rightMargin: 6
                                        verticalAlignment: Text.AlignVCenter
                                        text: "📅 " + backend.selectedDateInput + " " + backend.selectedTimeInput
                                        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                        color: theme.foreground
                                        font.pixelSize: 10
                                        elide: Text.ElideRight
                                    }
                                    TapHandler { onTapped: metadataDialog.open() }
                                }

                                // Moon Phase chip
                                Rectangle {
                                    id: moonChip
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 26
                                    Layout.preferredWidth: Math.min(108, moonChipText.implicitWidth + 12)
                                    Layout.minimumWidth: 32
                                    Layout.maximumWidth: 108
                                    radius: theme.leatherEnabled ? 3 : Math.max(theme.radius, 7)
                                    color: theme.leatherEnabled ? Qt.rgba(0, 0, 0, 0.30) : theme.surfaceElevated
                                    border.width: moonChip.activeFocus ? 2 : (theme.leatherEnabled ? 1 : 0)
                                    border.color: moonChip.activeFocus ? theme.accent : theme.leatherEdge
                                    activeFocusOnTab: true
                                    Accessible.role: Accessible.Button
                                    Accessible.name: qsTr("Moon phase: %1").arg(backend.selectedMoonPhase)
                                    Keys.onReturnPressed: metadataDialog.open()
                                    Keys.onSpacePressed: metadataDialog.open()

                                    Text {
                                        id: moonChipText
                                        anchors.fill: parent
                                        anchors.leftMargin: 6
                                        anchors.rightMargin: 6
                                        verticalAlignment: Text.AlignVCenter
                                        text: backend.selectedMoonEmoji + " " + backend.selectedMoonPhase
                                        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                        color: theme.foreground
                                        font.pixelSize: 10
                                        elide: Text.ElideRight
                                    }
                                    TapHandler { onTapped: metadataDialog.open() }
                                }

                                // Weather chip
                                Rectangle {
                                    id: weatherChip
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 26
                                    Layout.preferredWidth: Math.min(112, weatherChipText.implicitWidth + 12)
                                    Layout.minimumWidth: 32
                                    Layout.maximumWidth: 112
                                    radius: theme.leatherEnabled ? 3 : Math.max(theme.radius, 7)
                                    color: theme.leatherEnabled ? Qt.rgba(0, 0, 0, 0.30) : theme.surfaceElevated
                                    border.width: weatherChip.activeFocus ? 2 : (theme.leatherEnabled ? 1 : 0)
                                    border.color: weatherChip.activeFocus ? theme.accent : theme.leatherEdge
                                    activeFocusOnTab: true
                                    Accessible.role: Accessible.Button
                                    Accessible.name: backend.selectedWeather !== "" ? qsTr("Weather: %1").arg(backend.selectedWeather) : qsTr("Fetch weather")
                                    Keys.onReturnPressed: {
                                        if (backend.selectedWeather === "")
                                            backend.fetchWeatherForEntry();
                                        else
                                            metadataDialog.open();
                                    }
                                    Keys.onSpacePressed: {
                                        if (backend.selectedWeather === "")
                                            backend.fetchWeatherForEntry();
                                        else
                                            metadataDialog.open();
                                    }

                                    Text {
                                        id: weatherChipText
                                        anchors.fill: parent
                                        anchors.leftMargin: 6
                                        anchors.rightMargin: 6
                                        verticalAlignment: Text.AlignVCenter
                                        text: backend.selectedWeather !== "" ? backend.selectedWeather : qsTr("+ WX")
                                        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                        color: backend.selectedWeather !== "" ? theme.foreground : theme.muted
                                        font.pixelSize: 10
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
                                    Layout.preferredWidth: Math.min(118, locChipText.implicitWidth + 12)
                                    Layout.minimumWidth: 32
                                    Layout.maximumWidth: 118
                                    Layout.preferredHeight: 26
                                    radius: theme.leatherEnabled ? 3 : Math.max(theme.radius, 7)
                                    color: theme.leatherEnabled ? Qt.rgba(0, 0, 0, 0.30) : theme.surfaceElevated
                                    border.width: locChip.activeFocus ? 2 : (theme.leatherEnabled ? 1 : 0)
                                    border.color: locChip.activeFocus ? theme.accent : theme.leatherEdge
                                    activeFocusOnTab: true
                                    Accessible.role: Accessible.Button
                                    Accessible.name: backend.selectedLocation !== "" ? qsTr("Location: %1").arg(backend.selectedLocation) : qsTr("Set location")
                                    Keys.onReturnPressed: locationQuickMenu.popup(locChip, 0, locChip.height + 4)
                                    Keys.onSpacePressed: locationQuickMenu.popup(locChip, 0, locChip.height + 4)

                                    Text {
                                        id: locChipText
                                        anchors.fill: parent
                                        anchors.leftMargin: 6
                                        anchors.rightMargin: 6
                                        verticalAlignment: Text.AlignVCenter
                                        text: backend.selectedLocation !== "" ? ("📍 " + backend.selectedLocation) : qsTr("+ LOC")
                                        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                        color: backend.selectedLocation !== "" ? theme.foreground : theme.muted
                                        font.pixelSize: 10
                                        elide: Text.ElideRight
                                    }
                                    TapHandler { onTapped: locationQuickMenu.popup(locChip, 0, locChip.height + 4) }

                                    UiMenu {
                                        id: locationQuickMenu

                                        Instantiator {
                                            model: backend.favoriteLocations
                                            delegate: UiMenuItem {
                                                required property int index
                                                required property var modelData
                                                text: "★ " + modelData.label
                                                onTriggered: backend.applyFavoriteLocation(index)
                                            }
                                            onObjectAdded: function(index, object) { locationQuickMenu.insertItem(index, object) }
                                            onObjectRemoved: function(index, object) { locationQuickMenu.removeItem(object) }
                                        }

                                        MenuSeparator { visible: backend.favoriteLocations.length > 0 }

                                        UiMenuItem {
                                            text: qsTr("📍 Detect Current Location")
                                            onTriggered: backend.detectLocationForEntry()
                                        }
                                        UiMenuItem {
                                            text: qsTr("★ Save Current as Favorite")
                                            enabled: backend.selectedLocation !== ""
                                            onTriggered: backend.addFavoriteLocation(
                                                backend.selectedLocation, backend.selectedLatitude, backend.selectedLongitude)
                                        }
                                        UiMenuItem {
                                            text: qsTr("✎ Edit / Search Location...")
                                            onTriggered: metadataDialog.open()
                                        }
                                    }
                                }

                                Item { Layout.fillWidth: true }
                            }

                            // View Mode Switcher (PipMark-style stepped tabs)
                            Rectangle {
                                Layout.preferredWidth: modeRow.implicitWidth + 6
                                Layout.preferredHeight: 28
                                radius: theme.leatherEnabled ? 3 : Math.max(theme.radius, 8)
                                color: theme.leatherEnabled ? Qt.rgba(0, 0, 0, 0.30) : theme.surfaceElevated
                                border.width: theme.leatherEnabled ? 1 : 0
                                border.color: theme.leatherEdge

                                Row {
                                    id: modeRow
                                    anchors.centerIn: parent
                                    spacing: 2
                                    Repeater {
                                        model: [
                                            { id: "edit", label: theme.leatherEnabled ? qsTr("EDIT") : qsTr("Edit") },
                                            { id: "split", label: theme.leatherEnabled ? qsTr("SPLIT") : qsTr("Split") },
                                            { id: "preview", label: theme.leatherEnabled ? qsTr("PREVIEW") : qsTr("Preview") }
                                        ]
                                        delegate: Rectangle {
                                            id: modeBtn
                                            required property var modelData
                                            width: modeLbl.implicitWidth + 14
                                            height: 24
                                            radius: theme.leatherEnabled ? 2 : Math.max(theme.radius, 6)
                                            color: win.viewMode === modelData.id ? theme.accent : "transparent"
                                            border.width: modeBtn.activeFocus ? 1.5 : 0
                                            border.color: theme.accent
                                            activeFocusOnTab: true
                                            Accessible.role: Accessible.Button
                                            Accessible.name: qsTr("%1 mode").arg(modelData.label)
                                            Keys.onReturnPressed: win.viewMode = modelData.id
                                            Keys.onSpacePressed: win.viewMode = modelData.id

                                            Text {
                                                id: modeLbl
                                                anchors.centerIn: parent
                                                text: modeBtn.modelData.label
                                                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                                font.letterSpacing: theme.leatherEnabled ? 0.6 : 0
                                                color: win.viewMode === modeBtn.modelData.id ? theme.accentForeground : theme.foreground
                                                font.pixelSize: 11
                                                font.bold: win.viewMode === modeBtn.modelData.id
                                            }
                                            TapHandler { onTapped: win.viewMode = modeBtn.modelData.id }
                                        }
                                    }
                                }
                            }

                            Rectangle {
                                id: attachImgBtn
                                Layout.preferredWidth: 28
                                Layout.preferredHeight: 28
                                radius: Math.max(theme.radius, 7)
                                color: attachImgHover.hovered ? Qt.lighter(theme.surfaceElevated, 1.15) : theme.surfaceElevated
                                border.width: attachImgBtn.activeFocus ? 2 : 0
                                border.color: theme.accent
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Attach image")
                                Keys.onReturnPressed: backend.attachImageDialog()
                                Keys.onSpacePressed: backend.attachImageDialog()
                                HoverHandler { id: attachImgHover }
                                ToolTip.visible: attachImgHover.hovered
                                ToolTip.text: qsTr("Attach Image")
                                Text { anchors.centerIn: parent; text: "🖼"; font.pixelSize: 13 }
                                TapHandler { onTapped: backend.attachImageDialog() }
                            }

                            Rectangle {
                                id: attachPdfBtn
                                Layout.preferredWidth: 28
                                Layout.preferredHeight: 28
                                radius: Math.max(theme.radius, 7)
                                color: attachPdfHover.hovered ? Qt.lighter(theme.surfaceElevated, 1.15) : theme.surfaceElevated
                                border.width: attachPdfBtn.activeFocus ? 2 : 0
                                border.color: theme.accent
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Attach PDF")
                                Keys.onReturnPressed: backend.attachPdfDialog()
                                Keys.onSpacePressed: backend.attachPdfDialog()
                                HoverHandler { id: attachPdfHover }
                                ToolTip.visible: attachPdfHover.hovered
                                ToolTip.text: qsTr("Attach PDF")
                                Text { anchors.centerIn: parent; text: "📎"; font.pixelSize: 13 }
                                TapHandler { onTapped: backend.attachPdfDialog() }
                            }

                            Rectangle {
                                id: deleteEntryBtn
                                Layout.preferredWidth: 28
                                Layout.preferredHeight: 28
                                radius: Math.max(theme.radius, 7)
                                color: deleteBtnHover.hovered ? theme.danger : theme.surfaceElevated
                                border.width: deleteEntryBtn.activeFocus ? 2 : 0
                                border.color: theme.accent
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Delete entry")
                                Keys.onReturnPressed: deleteConfirmDialog.openForCurrent()
                                Keys.onSpacePressed: deleteConfirmDialog.openForCurrent()
                                Text {
                                    anchors.centerIn: parent
                                    text: "🗑"
                                    color: deleteBtnHover.hovered ? theme.dangerForeground : theme.foreground
                                    font.pixelSize: 12
                                }
                                HoverHandler { id: deleteBtnHover }
                                ToolTip.visible: deleteBtnHover.hovered
                                ToolTip.text: qsTr("Delete Entry")
                                TapHandler { onTapped: deleteConfirmDialog.openForCurrent() }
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
                                font.family: theme.titleFontFamily
                                Component.onCompleted: text = backend.selectedTitle
                                font.pixelSize: 20
                                font.bold: true
                                color: theme.pageInk
                                selectionColor: theme.accent
                                selectedTextColor: theme.accentForeground
                                verticalAlignment: TextInput.AlignVCenter
                                clip: true
                                onTextEdited: backend.updateTitle(text)
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: qsTr("Entry title...")
                                font.family: theme.titleFontFamily
                                color: theme.pageMuted
                                font.pixelSize: 20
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
                                    radius: theme.leatherEnabled ? 4 : Math.max(theme.radius, 7)
                                    color: theme.pageSurface
                                    border.width: 1
                                    border.color: theme.pageBorder

                                    RowLayout {
                                        id: tagRow
                                        anchors.centerIn: parent
                                        spacing: 4
                                        Text {
                                            text: "#" + modelData
                                            font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                            color: theme.pageAccent
                                            font.pixelSize: 11
                                        }
                                        Rectangle {
                                            Layout.preferredWidth: 20
                                            Layout.preferredHeight: 22
                                            color: "transparent"
                                            Accessible.role: Accessible.Button
                                            Accessible.name: qsTr("Remove tag %1").arg(modelData)
                                            ToolTip.visible: rmTagHover.hovered
                                            ToolTip.text: qsTr("Remove tag")
                                            HoverHandler { id: rmTagHover }
                                            Text {
                                                anchors.centerIn: parent
                                                text: "×"
                                                color: rmTagHover.hovered ? theme.danger : theme.pageMuted
                                                font.pixelSize: 12
                                            }
                                            TapHandler { onTapped: backend.removeTag(modelData) }
                                        }
                                    }
                                }
                            }

                            Rectangle {
                                width: 96
                                height: 24
                                radius: theme.leatherEnabled ? 4 : Math.max(theme.radius, 7)
                                color: "transparent"
                                border.color: newTagField.activeFocus ? theme.pageAccent : theme.pageBorder
                                border.width: newTagField.activeFocus ? 1.5 : 1

                                TextInput {
                                    id: newTagField
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    verticalAlignment: TextInput.AlignVCenter
                                    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                    font.pixelSize: 11
                                    color: theme.pageInk
                                    selectionColor: theme.accent
                                    selectedTextColor: theme.accentForeground
                                    Accessible.name: qsTr("Add tag")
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
                                    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                    color: theme.pageMuted
                                    font.pixelSize: 11
                                    visible: newTagField.text === ""
                                }
                            }
                        }

                        // Assets strip (polaroid-framed thumbnails + PDFs)
                        Flow {
                            Layout.fillWidth: true
                            Layout.topMargin: 4
                            spacing: 10
                            visible: backend.selectedAssets.length > 0

                            Repeater {
                                model: backend.selectedAssets
                                delegate: Item {
                                    id: assetTile
                                    required property var modelData
                                    width: modelData.isPdf ? pdfRow.implicitWidth + 24 : 78
                                    height: modelData.isPdf ? 28 : 58
                                    rotation: (!modelData.isPdf && theme.leatherEnabled) ? -1.0 : 0

                                    Rectangle {
                                        anchors.fill: parent
                                        radius: assetTile.modelData.isPdf ? (theme.leatherEnabled ? 4 : Math.max(theme.radius, 8)) : 3
                                        color: assetTile.modelData.isPdf
                                               ? theme.pageSurface
                                               : theme.pageCardBg
                                        border.color: assetMouse.containsMouse ? theme.accent : theme.pageCardBorder
                                        border.width: assetTile.modelData.isPdf ? 1 : 2
                                        clip: true

                                        Image {
                                            id: assetThumbImg
                                            anchors.fill: parent
                                            anchors.margins: 2
                                            visible: !assetTile.modelData.isPdf
                                            source: assetTile.modelData.fileUrl
                                            fillMode: Image.PreserveAspectCrop
                                            asynchronous: true
                                        }
                                        Text {
                                            anchors.centerIn: parent
                                            visible: !assetTile.modelData.isPdf
                                                     && (assetThumbImg.status === Image.Loading || assetThumbImg.status === Image.Error)
                                            text: assetThumbImg.status === Image.Error ? "⚠" : "⋯"
                                            color: assetThumbImg.status === Image.Error ? theme.danger : theme.pageMuted
                                            font.pixelSize: 13
                                            Accessible.name: assetThumbImg.status === Image.Error
                                                             ? qsTr("Image failed to load")
                                                             : qsTr("Loading image")
                                        }

                                        RowLayout {
                                            id: pdfRow
                                            anchors.verticalCenter: parent.verticalCenter
                                            anchors.left: parent.left
                                            anchors.leftMargin: 8
                                            visible: assetTile.modelData.isPdf
                                            spacing: 4
                                            Text {
                                                text: "📄 " + assetTile.modelData.fileName
                                                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                                color: theme.pageInk
                                                font.pixelSize: 11
                                            }
                                        }

                                        MouseArea {
                                            id: assetMouse
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: backend.openAsset(assetTile.modelData.relativePath)
                                        }
                                    }

                                    // Red circle with white X delete button (24x24 AA hit target)
                                    Item {
                                        id: deleteAssetHitArea
                                        width: 24
                                        height: 24
                                        anchors.top: parent.top
                                        anchors.right: parent.right
                                        anchors.topMargin: -9
                                        anchors.rightMargin: -9
                                        z: 5
                                        activeFocusOnTab: true
                                        Accessible.role: Accessible.Button
                                        Accessible.name: assetTile.modelData.isPdf
                                                         ? qsTr("Delete attachment %1").arg(assetTile.modelData.fileName)
                                                         : qsTr("Delete image %1").arg(assetTile.modelData.fileName)
                                        Keys.onReturnPressed: deleteAssetConfirmDialog.openForAsset(assetTile.modelData)
                                        Keys.onSpacePressed: deleteAssetConfirmDialog.openForAsset(assetTile.modelData)

                                        Rectangle {
                                            id: deleteAssetBadge
                                            width: 18
                                            height: 18
                                            radius: 9
                                            anchors.centerIn: parent
                                            color: delAssetMouse.containsMouse ? theme.dangerHover : theme.danger
                                            border.width: deleteAssetHitArea.activeFocus ? 2 : 1.5
                                            border.color: deleteAssetHitArea.activeFocus ? theme.accent : theme.badgeRing

                                            // Crisp centered X drawn with two thin rotated bars
                                            Rectangle {
                                                anchors.centerIn: parent
                                                width: 8
                                                height: 1.8
                                                radius: 0.9
                                                color: theme.dangerForeground
                                                rotation: 45
                                            }
                                            Rectangle {
                                                anchors.centerIn: parent
                                                width: 8
                                                height: 1.8
                                                radius: 0.9
                                                color: theme.dangerForeground
                                                rotation: -45
                                            }
                                        }

                                        ToolTip.visible: delAssetMouse.containsMouse
                                        ToolTip.text: assetTile.modelData.isPdf
                                                      ? qsTr("Delete attachment")
                                                      : qsTr("Delete image")
                                        ToolTip.delay: 250

                                        MouseArea {
                                            id: delAssetMouse
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            preventStealing: true
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: function(mouse) {
                                                mouse.accepted = true;
                                                deleteAssetConfirmDialog.openForAsset(assetTile.modelData);
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.pageBorder }

                    // External sync update banner (shown only when disk changed while editor has unsaved edits)
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: extSyncRow.implicitHeight + 12
                        visible: backend.externalUpdateAvailable
                        color: theme.warningBg
                        border.width: 1
                        border.color: theme.warning

                        RowLayout {
                            id: extSyncRow
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 8

                            Text {
                                Layout.fillWidth: true
                                text: qsTr("⚠ This entry was updated on disk by sync while you had unsaved edits.")
                                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                color: theme.pageInk
                                font.pixelSize: 11
                                wrapMode: Text.Wrap
                            }

                            UiButton {
                                implicitHeight: 26
                                text: qsTr("Reload Disk")
                                highlighted: true
                                font.pixelSize: 11
                                onClicked: backend.reloadCurrentEntryFromDisk()
                            }

                            UiButton {
                                implicitHeight: 26
                                text: qsTr("Keep Mine")
                                font.pixelSize: 11
                                onClicked: backend.dismissExternalUpdate()
                            }
                        }
                    }

                    // Syncthing conflict resolution banner
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: conflictRow.implicitHeight + 12
                        visible: backend.selectedIsConflict
                        color: theme.warningBg
                        border.width: 1
                        border.color: theme.warning

                        RowLayout {
                            id: conflictRow
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 8

                            Text {
                                Layout.fillWidth: true
                                text: backend.selectedConflictInfo !== ""
                                      ? qsTr("⚠ Syncthing conflict copy (%1)").arg(backend.selectedConflictInfo)
                                      : qsTr("⚠ Syncthing conflict copy")
                                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                color: theme.pageInk
                                font.pixelSize: 11
                                font.bold: true
                                elide: Text.ElideRight
                            }

                            UiButton {
                                implicitHeight: 26
                                text: qsTr("Keep as New Entry")
                                highlighted: true
                                font.pixelSize: 11
                                onClicked: backend.keepConflictAsNewEntry()
                            }

                            UiButton {
                                implicitHeight: 26
                                text: qsTr("Discard...")
                                font.pixelSize: 11
                                onClicked: deleteConfirmDialog.openForCurrent()
                            }
                        }
                    }

                    // Inline weather / location error banner with Retry & Dismiss
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: wxErrRow.implicitHeight + 12
                        visible: backend.weatherError !== ""
                        color: theme.warningBg
                        border.width: 1
                        border.color: theme.danger

                        RowLayout {
                            id: wxErrRow
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 8

                            Text {
                                Layout.fillWidth: true
                                text: "⚠ " + backend.weatherError
                                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                color: theme.pageInk
                                font.pixelSize: 11
                                wrapMode: Text.Wrap
                            }

                            UiButton {
                                implicitHeight: 26
                                text: qsTr("Retry")
                                highlighted: true
                                font.pixelSize: 11
                                onClicked: backend.retryLastWeatherAction()
                            }

                            UiButton {
                                implicitHeight: 26
                                text: qsTr("Dismiss")
                                font.pixelSize: 11
                                onClicked: backend.clearWeatherError()
                            }
                        }
                    }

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

                            Item {
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                Layout.fillHeight: true
                                visible: win.viewMode === "edit" || win.viewMode === "split"

                                LineNumberGutter {
                                    id: editorLineNumbers
                                    anchors.left: parent.left
                                    anchors.top: parent.top
                                    anchors.bottom: parent.bottom
                                    width: suggestedWidth
                                    document: bodyEditor.textDocument
                                    font: bodyEditor.font
                                    scrollY: editorScroll.contentY
                                    topPadding: bodyEditor.topPadding
                                    cursorPosition: bodyEditor.cursorPosition
                                    textColor: theme.pageMuted
                                    activeColor: theme.pageAccent
                                    backgroundColor: theme.isPaperMode
                                                     ? Qt.darker(theme.pageBg, 1.03)
                                                     : Qt.rgba(0, 0, 0, 0.16)
                                    dividerColor: theme.pageBorder
                                }

                                RuledPageOverlay {
                                    anchors.left: editorLineNumbers.right
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    anchors.bottom: parent.bottom
                                    active: theme.isPaperMode
                                    marginX: 10
                                    topOffset: 36
                                    lineStep: 23
                                }

                                Flickable {
                                    id: editorScroll
                                    anchors.left: editorLineNumbers.right
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    anchors.bottom: parent.bottom
                                    clip: true
                                    boundsBehavior: Flickable.StopAtBounds
                                    maximumFlickVelocity: 2500 * Math.max(1.0, backend.scrollSpeed * 0.6)
                                    flickDeceleration: 1500
                                    contentWidth: width
                                    contentHeight: Math.max(height, bodyEditor.contentHeight + bodyEditor.topPadding + bodyEditor.bottomPadding)

                                    FastWheelHandler {
                                        targetFlickable: editorScroll
                                    }

                                    TextArea {
                                    id: bodyEditor
                                    width: win.viewMode === "edit"
                                           ? Math.min(editorScroll.width, win.maxProseWidth)
                                           : editorScroll.width
                                    x: win.viewMode === "edit"
                                       ? Math.max(0, Math.floor((editorScroll.width - width) / 2))
                                       : 0
                                    height: Math.max(editorScroll.height, contentHeight + topPadding + bottomPadding)
                                    wrapMode: TextEdit.Wrap
                                    color: theme.pageInk
                                    selectionColor: theme.accent
                                    selectedTextColor: theme.accentForeground
                                    font.family: theme.editorFontFamily
                                    font.pixelSize: theme.isPaperMode ? 14 : 13
                                    leftPadding: 12
                                    rightPadding: 22
                                    topPadding: 18
                                    bottomPadding: 18
                                    background: null
                                    Component.onCompleted: {
                                        win.loadedEntryId = backend.selectedId;
                                        text = backend.selectedBody;
                                        backend.attachHighlighter(bodyEditor.textDocument);
                                    }

                                    onCursorRectangleChanged: {
                                        var r = cursorRectangle;
                                        if (r.y < editorScroll.contentY)
                                            editorScroll.contentY = Math.max(0, r.y - 12);
                                        else if (r.y + r.height + 24 > editorScroll.contentY + editorScroll.height)
                                            editorScroll.contentY = Math.max(0, Math.min(editorScroll.contentHeight - editorScroll.height, r.y + r.height + 24 - editorScroll.height));
                                    }

                                    onTextChanged: {
                                        if (text !== backend.selectedBody)
                                            backend.updateBody(text);
                                    }

                                    Keys.priority: Keys.BeforeItem
                                    Keys.onShortcutOverride: function(event) {
                                        if (backend.hasSelection && win.isPasteKeyEvent(event))
                                            event.accepted = true;
                                    }

                                    Keys.onPressed: function(event) {
                                        if (backend.hasSelection && win.isPasteKeyEvent(event)) {
                                            win.pasteIntoActivePane();
                                            event.accepted = true;
                                        }
                                    }

                                        TapHandler {
                                            acceptedButtons: Qt.RightButton
                                            onTapped: function(eventPoint) {
                                                var clickIdx = bodyEditor.positionAt(eventPoint.position.x, eventPoint.position.y);
                                                if (bodyEditor.selectedText.length === 0 && clickIdx >= 0)
                                                    bodyEditor.cursorPosition = clickIdx;
                                                var pos = clickIdx >= 0 ? clickIdx : bodyEditor.cursorPosition;
                                                var pt = bodyEditor.mapToItem(null, eventPoint.position.x, eventPoint.position.y);
                                                editorContextPopup.issue = backend.issueAtCursor(pos);
                                                editorContextPopup.hasSelection = bodyEditor.selectedText.length > 0;
                                                editorContextPopup.hasText = bodyEditor.text.length > 0;
                                                editorContextPopup.openAt(pt.x, pt.y, win.width, win.height);
                                            }
                                        }

                                        Text {
                                            x: bodyEditor.leftPadding
                                            y: bodyEditor.topPadding
                                            text: qsTr("Write your thoughts in Markdown... Right-click to format or Ctrl+V to paste images.")
                                            color: theme.pageMuted
                                            font.family: theme.editorFontFamily
                                            font.pixelSize: 13
                                            visible: bodyEditor.text === ""
                                        }
                                    }
                                }

                                JournalScrollBar {
                                    targetFlickable: editorScroll
                                    orientation: Qt.Vertical
                                    anchors.top: parent.top
                                    anchors.bottom: parent.bottom
                                    anchors.right: parent.right
                                }
                            }

                            Rectangle {
                                Layout.preferredWidth: 1
                                Layout.fillHeight: true
                                color: theme.pageBorder
                                visible: win.viewMode === "split"
                            }

                            Item {
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                Layout.fillHeight: true
                                visible: win.viewMode === "preview" || win.viewMode === "split"

                                ColumnLayout {
                                    anchors.fill: parent
                                    spacing: 0

                                    // Compact inline rich-text toolbar for editing directly inside the View pane
                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 34
                                        visible: win.viewMode === "preview"
                                        color: theme.pageSurface
                                        border.width: 0

                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.leftMargin: 12
                                            anchors.rightMargin: 12
                                            spacing: 4

                                            Repeater {
                                                model: [
                                                    { id: "h1", label: "H1", tip: qsTr("Heading 1"), bold: true, italic: false, strike: false, under: false },
                                                    { id: "h2", label: "H2", tip: qsTr("Heading 2"), bold: true, italic: false, strike: false, under: false },
                                                    { id: "h3", label: "H3", tip: qsTr("Heading 3"), bold: true, italic: false, strike: false, under: false },
                                                    { id: "p",  label: "P",  tip: qsTr("Paragraph"), bold: false, italic: false, strike: false, under: false },
                                                    { id: "bold", label: "B", tip: qsTr("Bold"), bold: true, italic: false, strike: false, under: false },
                                                    { id: "italic", label: "I", tip: qsTr("Italic"), bold: false, italic: true, strike: false, under: false },
                                                    { id: "underline", label: "U", tip: qsTr("Underline"), bold: false, italic: false, strike: false, under: true },
                                                    { id: "strike", label: "S", tip: qsTr("Strikethrough"), bold: false, italic: false, strike: true, under: false },
                                                    { id: "code", label: "`", tip: qsTr("Inline Code"), bold: true, italic: false, strike: false, under: false }
                                                ]
                                                delegate: Rectangle {
                                                    id: viewFmtBtn
                                                    required property var modelData
                                                    Layout.preferredWidth: 26
                                                    Layout.preferredHeight: 24
                                                    radius: theme.leatherEnabled ? 3 : 6
                                                    color: viewFmtHover.hovered ? theme.accent : "transparent"
                                                    border.width: viewFmtBtn.activeFocus ? 2 : 1
                                                    border.color: (viewFmtHover.hovered || viewFmtBtn.activeFocus) ? theme.accent : theme.pageBorder
                                                    activeFocusOnTab: true
                                                    Accessible.role: Accessible.Button
                                                    Accessible.name: viewFmtBtn.modelData.tip
                                                    Keys.onReturnPressed: {
                                                        backend.applyRichTextFormat(previewArea.textDocument, previewArea.selectionStart, previewArea.selectionEnd, viewFmtBtn.modelData.id);
                                                        previewArea.forceActiveFocus();
                                                    }
                                                    Keys.onSpacePressed: {
                                                        backend.applyRichTextFormat(previewArea.textDocument, previewArea.selectionStart, previewArea.selectionEnd, viewFmtBtn.modelData.id);
                                                        previewArea.forceActiveFocus();
                                                    }

                                                    Text {
                                                        anchors.centerIn: parent
                                                        text: viewFmtBtn.modelData.label
                                                        font.family: theme.uiFontFamily
                                                        font.pixelSize: 11
                                                        font.bold: viewFmtBtn.modelData.bold
                                                        font.italic: viewFmtBtn.modelData.italic
                                                        font.underline: viewFmtBtn.modelData.under
                                                        font.strikeout: viewFmtBtn.modelData.strike
                                                        color: viewFmtHover.hovered ? theme.accentForeground : theme.pageInk
                                                    }

                                                    HoverHandler { id: viewFmtHover }
                                                    ToolTip.visible: viewFmtHover.hovered
                                                    ToolTip.text: viewFmtBtn.modelData.tip
                                                    TapHandler {
                                                        onTapped: {
                                                            backend.applyRichTextFormat(previewArea.textDocument,
                                                                                        previewArea.selectionStart,
                                                                                        previewArea.selectionEnd,
                                                                                        viewFmtBtn.modelData.id);
                                                            previewArea.forceActiveFocus();
                                                        }
                                                    }
                                                }
                                            }

                                            Item { Layout.fillWidth: true }

                                            Text {
                                                text: qsTr("Editable preview")
                                                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                                color: theme.pageMuted
                                                font.pixelSize: 10
                                            }
                                        }

                                        Rectangle {
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.bottom: parent.bottom
                                            height: 1
                                            color: theme.pageBorder
                                        }
                                    }

                                    Item {
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true

                                        Flickable {
                                            id: previewScroll
                                            anchors.fill: parent
                                            clip: true
                                            boundsBehavior: Flickable.StopAtBounds
                                            maximumFlickVelocity: 2500 * Math.max(1.0, backend.scrollSpeed * 0.6)
                                            flickDeceleration: 1500
                                            contentWidth: width
                                            contentHeight: Math.max(height, previewArea.contentHeight + previewArea.topPadding + previewArea.bottomPadding)
                                            onWidthChanged: {
                                                var availW = win.viewMode === "preview"
                                                           ? Math.min(width, win.maxProseWidth)
                                                           : width;
                                                var nextW = Math.max(200, Math.floor(availW - 44));
                                                if (Math.abs(nextW - win.lastPreviewWidth) > 12 && !previewArea.activeFocus)
                                                    win.syncPreviewFromBackend(false);
                                            }

                                            FastWheelHandler {
                                                targetFlickable: previewScroll
                                            }

                                            TextArea {
                                                id: previewArea
                                                width: win.viewMode === "preview"
                                                       ? Math.min(previewScroll.width, win.maxProseWidth)
                                                       : previewScroll.width
                                                x: win.viewMode === "preview"
                                                   ? Math.max(0, Math.floor((previewScroll.width - width) / 2))
                                                   : 0
                                                height: Math.max(previewScroll.height, contentHeight + topPadding + bottomPadding)
                                                readOnly: false
                                                selectByMouse: true
                                                textFormat: TextEdit.RichText
                                                wrapMode: TextEdit.Wrap
                                                color: theme.pageInk
                                                selectionColor: theme.accent
                                                selectedTextColor: theme.accentForeground
                                                font.family: theme.editorFontFamily
                                                font.pixelSize: theme.isPaperMode ? 14 : 13
                                                padding: 18
                                                rightPadding: 24
                                                background: null
                                                Component.onCompleted: win.syncPreviewFromBackend(true)
                                                onLinkActivated: function(link) { Qt.openUrlExternally(link) }
                                                onTextChanged: {
                                                    if (!win.syncingPreview && previewArea.activeFocus)
                                                        previewEditSyncTimer.restart();
                                                }
                                                onActiveFocusChanged: {
                                                    if (!activeFocus && previewEditSyncTimer.running) {
                                                        previewEditSyncTimer.stop();
                                                        backend.updateBodyFromDocument(previewArea.textDocument);
                                                    }
                                                }

                                                Keys.priority: Keys.BeforeItem
                                                Keys.onShortcutOverride: function(event) {
                                                    if (backend.hasSelection && win.isPasteKeyEvent(event))
                                                        event.accepted = true;
                                                }

                                                Keys.onPressed: function(event) {
                                                    if (backend.hasSelection && win.isPasteKeyEvent(event)) {
                                                        win.pasteIntoActivePane();
                                                        event.accepted = true;
                                                    }
                                                }
                                                onCursorRectangleChanged: {
                                                    if (!activeFocus)
                                                        return;
                                                    var r = cursorRectangle;
                                                    if (r.y < previewScroll.contentY)
                                                        previewScroll.contentY = Math.max(0, r.y - 12);
                                                    else if (r.y + r.height + 24 > previewScroll.contentY + previewScroll.height)
                                                        previewScroll.contentY = Math.max(0, Math.min(previewScroll.contentHeight - previewScroll.height, r.y + r.height + 24 - previewScroll.height));
                                                }

                                                TapHandler {
                                                    acceptedButtons: Qt.RightButton
                                                    onTapped: function(eventPoint) {
                                                        var pt = previewArea.mapToItem(null, eventPoint.position.x, eventPoint.position.y);
                                                        win.openPreviewContextMenu(pt.x, pt.y);
                                                    }
                                                }
                                            }
                                        }

                                        // Dedicated drag-and-drop overlay on top of the Preview/View pane
                                        DropArea {
                                            id: previewDropArea
                                            anchors.fill: parent
                                            z: 10
                                            onDropped: function(drop) {
                                                if (!backend.hasSelection || !drop.hasUrls)
                                                    return;
                                                var pt = previewDropArea.mapToItem(previewArea, drop.x, drop.y);
                                                var dropPos = previewArea.positionAt(pt.x, pt.y);
                                                var maxW = Math.max(200, Math.floor(previewScroll.width - 44));
                                                for (var i = 0; i < drop.urls.length; ++i) {
                                                    backend.attachFileIntoRichDocument(
                                                        previewArea.textDocument,
                                                        drop.urls[i].toString(),
                                                        dropPos >= 0 ? dropPos : previewArea.cursorPosition,
                                                        maxW);
                                                }
                                                previewArea.forceActiveFocus();
                                            }
                                        }

                                        Rectangle {
                                            anchors.fill: parent
                                            anchors.margins: 8
                                            z: 11
                                            visible: previewDropArea.containsDrag
                                            radius: theme.leatherEnabled ? 5 : 8
                                            color: Qt.rgba(0.18, 0.56, 0.78, 0.16)
                                            border.width: 2
                                            border.color: theme.pageAccent

                                            Text {
                                                anchors.centerIn: parent
                                                text: qsTr("Drop image or PDF to insert")
                                                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                                font.pixelSize: 13
                                                font.bold: true
                                                color: theme.pageInk
                                            }
                                        }

                                        JournalScrollBar {
                                            targetFlickable: previewScroll
                                            orientation: Qt.Vertical
                                            anchors.top: parent.top
                                            anchors.bottom: parent.bottom
                                            anchors.right: parent.right
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Bottom Status Bar (PipMark telemetry footer)
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 32
                        color: theme.leatherEnabled ? theme.leatherPocket : theme.surface
                        border.width: theme.leatherEnabled ? 1 : 0
                        border.color: theme.leatherEdge

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 10

                            Text {
                                text: {
                                    var countText = backend.selectedWordCount.toLocaleString(Qt.locale(), 'f', 0);
                                    void translator.language;
                                    return theme.leatherEnabled
                                           ? qsTr("%1 WDS").arg(countText)
                                           : qsTr("%1 words").arg(countText);
                                }
                                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                font.letterSpacing: theme.leatherEnabled ? 0.5 : 0
                                color: theme.muted
                                font.pixelSize: 11
                            }

                            Text {
                                text: theme.leatherEnabled
                                      ? (backend.dirty ? qsTr("UNSAVED") : qsTr("SAVED"))
                                      : (backend.dirty ? qsTr("Unsaved...") : qsTr("Saved"))
                                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                font.letterSpacing: theme.leatherEnabled ? 0.5 : 0
                                color: backend.dirty ? theme.accent : theme.muted
                                font.pixelSize: 11
                                font.bold: backend.dirty
                            }

                            Rectangle {
                                id: proofPill
                                implicitWidth: proofText.implicitWidth + 14
                                implicitHeight: 24
                                radius: theme.leatherEnabled ? 3 : Math.max(theme.radius, 6)
                                color: theme.leatherEnabled ? Qt.rgba(0, 0, 0, 0.30) : theme.surfaceElevated
                                border.width: proofPill.activeFocus ? 1.5 : (theme.leatherEnabled ? 1 : 0)
                                border.color: (proofPill.activeFocus || (backend.spellIssueCount + backend.grammarIssueCount) > 0)
                                              ? theme.accent : theme.leatherEdge
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Open proofread report")
                                Keys.onReturnPressed: proofreadDialog.open()
                                Keys.onSpacePressed: proofreadDialog.open()

                                Text {
                                    id: proofText
                                    anchors.centerIn: parent
                                    text: {
                                        if (backend.spellCheckEnabled && !backend.hasSpellDictionary && backend.grammarIssueCount === 0)
                                            return qsTr("⚠ NO DICT");
                                        var total = backend.spellIssueCount + backend.grammarIssueCount;
                                        if (total === 0)
                                            return theme.leatherEnabled ? qsTr("✓ PROOF OK") : qsTr("✓ Proofread OK");
                                        return qsTr("✎ %1S · %2G")
                                            .arg(backend.spellIssueCount)
                                            .arg(backend.grammarIssueCount);
                                    }
                                    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                    color: (backend.spellIssueCount + backend.grammarIssueCount) > 0
                                           ? theme.accent : theme.muted
                                    font.pixelSize: 11
                                }
                                TapHandler { onTapped: proofreadDialog.open() }
                            }

                            RowLayout {
                                visible: backend.importExportBusy || backend.isBusy
                                spacing: 6

                                BusyIndicator {
                                    Layout.preferredWidth: 16
                                    Layout.preferredHeight: 16
                                    running: backend.importExportBusy || backend.isBusy
                                }

                                Text {
                                    text: backend.importExportBusy
                                          ? (backend.importExportStatusText !== "" ? backend.importExportStatusText : qsTr("Working..."))
                                          : qsTr("Syncing...")
                                    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                    color: theme.accent
                                    font.pixelSize: 11
                                    font.bold: true
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: (backend.importExportBusy || backend.isBusy) ? "" : backend.statusMessage
                                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                color: theme.muted
                                font.pixelSize: 11
                                elide: Text.ElideMiddle
                            }

                            // Field Folio quick toggles (PipMark-style footer pills)
                            Rectangle {
                                id: pageModePill
                                visible: theme.leatherEnabled
                                implicitWidth: pageModeLbl.implicitWidth + 14
                                implicitHeight: 24
                                radius: 3
                                color: pageModeHover.hovered ? theme.accent : Qt.rgba(0, 0, 0, 0.30)
                                border.width: pageModePill.activeFocus ? 2 : 1
                                border.color: (pageModePill.activeFocus || !theme.isPaperMode) ? theme.accent : theme.brass
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Toggle slate or paper page mode")
                                Keys.onReturnPressed: backend.setPageMode(theme.isPaperMode ? "slate" : "paper")
                                Keys.onSpacePressed: backend.setPageMode(theme.isPaperMode ? "slate" : "paper")

                                HoverHandler { id: pageModeHover }
                                Text {
                                    id: pageModeLbl
                                    anchors.centerIn: parent
                                    text: theme.isPaperMode ? qsTr("PAGE:PAPER") : qsTr("PAGE:SLATE")
                                    font.family: theme.uiFontFamily
                                    font.letterSpacing: 0.5
                                    color: pageModeHover.hovered ? theme.accentForeground : (theme.isPaperMode ? theme.brassHighlight : theme.accent)
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                                TapHandler { onTapped: backend.setPageMode(theme.isPaperMode ? "slate" : "paper") }
                            }

                            Rectangle {
                                id: crtPill
                                visible: theme.leatherEnabled && !theme.isPaperMode
                                implicitWidth: crtLbl.implicitWidth + 12
                                implicitHeight: 24
                                radius: 3
                                color: crtHover.hovered ? theme.accent : Qt.rgba(0, 0, 0, 0.30)
                                border.width: crtPill.activeFocus ? 2 : 1
                                border.color: (crtPill.activeFocus || theme.scanlinesEnabled) ? theme.accent : theme.leatherEdge
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Toggle CRT scanlines")
                                Keys.onReturnPressed: backend.setScanlinesEnabled(!theme.scanlinesEnabled)
                                Keys.onSpacePressed: backend.setScanlinesEnabled(!theme.scanlinesEnabled)

                                HoverHandler { id: crtHover }
                                Text {
                                    id: crtLbl
                                    anchors.centerIn: parent
                                    text: theme.scanlinesEnabled ? qsTr("CRT:ON") : qsTr("CRT:OFF")
                                    font.family: theme.uiFontFamily
                                    font.letterSpacing: 0.5
                                    color: crtHover.hovered ? theme.accentForeground : (theme.scanlinesEnabled ? theme.accent : theme.muted)
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                                TapHandler { onTapped: backend.setScanlinesEnabled(!theme.scanlinesEnabled) }
                            }

                            Rectangle {
                                id: spinePill
                                visible: theme.leatherEnabled && !theme.isHolotape
                                implicitWidth: spineLbl.implicitWidth + 12
                                implicitHeight: 24
                                radius: 3
                                color: spineHover.hovered ? theme.accent : Qt.rgba(0, 0, 0, 0.30)
                                border.width: spinePill.activeFocus ? 2 : 1
                                border.color: spinePill.activeFocus ? theme.accent : theme.leatherEdge
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Toggle spine binding style")
                                Keys.onReturnPressed: backend.setSpineStyle(theme.spineStyle === "rings" ? "bands" : "rings")
                                Keys.onSpacePressed: backend.setSpineStyle(theme.spineStyle === "rings" ? "bands" : "rings")

                                HoverHandler { id: spineHover }
                                Text {
                                    id: spineLbl
                                    anchors.centerIn: parent
                                    text: theme.spineStyle === "rings" ? qsTr("RINGS") : qsTr("BANDS")
                                    font.family: theme.uiFontFamily
                                    font.letterSpacing: 0.5
                                    color: spineHover.hovered ? theme.accentForeground : theme.brassHighlight
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                                TapHandler { onTapped: backend.setSpineStyle(theme.spineStyle === "rings" ? "bands" : "rings") }
                            }

                            Rectangle {
                                visible: theme.isHolotape
                                implicitWidth: deckLbl.implicitWidth + 10
                                implicitHeight: 22
                                radius: 3
                                color: Qt.rgba(0, 0, 0, 0.35)
                                border.width: 1
                                border.color: theme.accent

                                Text {
                                    id: deckLbl
                                    anchors.centerIn: parent
                                    text: backend.journaledToday ? qsTr("DECK:SYNC") : qsTr("DECK:TAPE")
                                    font.family: theme.uiFontFamily
                                    font.letterSpacing: 0.5
                                    color: backend.journaledToday ? theme.success : theme.accent
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                            }

                            Text {
                                visible: backend.selectedId !== ""
                                text: backend.selectedId
                                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                                color: theme.muted
                                font.pixelSize: 10
                            }
                        }
                    }
                }
            }
                }
            }
        }

        JournalScrollBar {
            targetFlickable: mainScroll
            orientation: Qt.Horizontal
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
        }
        JournalScrollBar {
            targetFlickable: mainScroll
            orientation: Qt.Vertical
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.right: parent.right
        }

        EditorContextPopup {
            id: editorContextPopup
            objectName: "editorContextPopup"
            onReplaceRequested: function(start, length, replacement) {
                backend.applyTextReplacement(start, length, replacement);
            }
            onAddDictionaryRequested: function(word) {
                backend.addWordToPersonalDictionary(word);
            }
            onIgnoreOnceRequested: function(word) {
                backend.ignoreWordForSession(word);
            }
            onIgnoreRuleRequested: function(ruleId) {
                backend.ignoreGrammarRule(ruleId);
            }
            onFormatAction: function(actionId) {
                win.runEditorFormatAction(actionId);
            }
            onCutRequested: bodyEditor.cut()
            onCopyRequested: bodyEditor.copy()
            onPasteRequested: {
                win.pasteIntoActivePane();
            }
            onSelectAllRequested: bodyEditor.selectAll()
        }

        CompactContextMenu {
            id: compactContextMenu
            onActionTriggered: function(action) {
                if (action === "j_filter") {
                    win.workspaceMode = "editor";
                    backend.setActiveJournal(win.contextTarget);
                } else if (action === "j_new_entry") {
                    win.workspaceMode = "editor";
                    backend.setActiveJournal(win.contextTarget);
                    backend.newEntry();
                    bodyEditor.forceActiveFocus();
                } else if (action === "j_icon") {
                    journalDialog.openEditIcon(win.contextTarget);
                } else if (action === "j_pdf") {
                    backend.setActiveJournal(win.contextTarget);
                    exportPdfDialog.open();
                } else if (action === "j_dayone") {
                    backend.setActiveJournal(win.contextTarget);
                    importExportDialog.open();
                } else if (action === "j_new_journal") {
                    journalDialog.openCreate();
                } else if (action === "e_open") {
                    backend.selectEntry(win.contextTarget);
                    win.workspaceMode = "editor";
                } else if (action === "e_meta") {
                    backend.selectEntry(win.contextTarget);
                    metadataDialog.open();
                } else if (action === "e_pdf") {
                    backend.selectEntry(win.contextTarget);
                    exportPdfDialog.open();
                } else if (action === "e_delete") {
                    deleteConfirmDialog.openForEntry(win.contextTarget, win.contextTargetTitle);
                } else if (action === "p_copy") {
                    previewArea.copy();
                } else if (action === "p_paste") {
                    previewArea.forceActiveFocus();
                    win.pasteIntoActivePane();
                } else if (action === "p_edit") {
                    win.viewMode = "edit";
                } else if (action === "p_split") {
                    win.viewMode = "split";
                } else if (action === "p_proof") {
                    proofreadDialog.open();
                } else if (action === "p_pdf") {
                    exportPdfDialog.open();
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
        SetupStorageDialog { id: setupStorageDialog }
        ExportPdfDialog { id: exportPdfDialog }
        ImportExportDialog { id: importExportDialog }
        HelpOverlay { id: helpOverlay }

        Dialog {
            id: deleteConfirmDialog
            objectName: "deleteConfirmDialog"
            title: qsTr("Delete Entry")
            modal: true
            anchors.centerIn: parent
            width: Math.min(410, parent ? parent.width - 32 : 410)
            height: Math.min(delCol.implicitHeight + delFooter.implicitHeight + 76, parent ? parent.height - 32 : 240)
            padding: 16
            header: UiDialogHeader { title: deleteConfirmDialog.title }

            Material.theme: theme.isDark ? Material.Dark : Material.Light
            Material.accent: theme.accent
            Material.roundedScale: theme.radius

            property string targetEntryId: ""
            property string targetEntryTitle: ""

            function openForCurrent() {
                if (backend.hasSelection)
                    openForEntry(backend.selectedId, backend.selectedTitle);
            }

            function openForEntry(entryId, entryTitle) {
                if (!entryId || entryId === "")
                    return;
                targetEntryId = entryId;
                targetEntryTitle = entryTitle || "";
                open();
                cancelDelBtn.forceActiveFocus();
            }

            background: Rectangle {
                color: theme.surface
                border.color: theme.border
                border.width: 1
                radius: Math.max(theme.radius, 12)
            }

            contentItem: ColumnLayout {
                id: delCol
                spacing: 6

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Are you sure you want to delete \"%1\"?")
                              .arg(deleteConfirmDialog.targetEntryTitle !== "" ? deleteConfirmDialog.targetEntryTitle : qsTr("Untitled Entry"))
                    color: theme.foreground
                    font.pixelSize: 12
                    font.bold: true
                    wrapMode: Text.Wrap
                }

                Label {
                    Layout.fillWidth: true
                    text: qsTr("This permanently removes the Markdown entry file and any exclusive files in its Assets folder. This cannot be undone.")
                    color: theme.muted
                    font.pixelSize: 11
                    wrapMode: Text.Wrap
                }
            }

            footer: Item {
                implicitHeight: delFooter.implicitHeight + 20

                RowLayout {
                    id: delFooter
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 20
                    anchors.topMargin: 4
                    anchors.bottomMargin: 14
                    spacing: 8

                    Item { Layout.fillWidth: true }

                    UiButton {
                        id: cancelDelBtn
                        text: qsTr("Cancel")
                        onClicked: deleteConfirmDialog.close()
                    }

                    Rectangle {
                        id: confirmDeleteBtn
                        objectName: "confirmDeleteBtn"
                        Layout.preferredWidth: confirmDelLbl.implicitWidth + 24
                        Layout.preferredHeight: 30
                        radius: Math.max(theme.radius, 8)
                        color: confirmDelHover.hovered ? theme.dangerHover : theme.danger

                        Text {
                            id: confirmDelLbl
                            anchors.centerIn: parent
                            text: qsTr("Delete")
                            color: theme.dangerForeground
                            font.pixelSize: 12
                            font.bold: true
                        }

                        HoverHandler { id: confirmDelHover }
                        TapHandler {
                            onTapped: {
                                backend.deleteEntryById(deleteConfirmDialog.targetEntryId);
                                deleteConfirmDialog.close();
                            }
                        }
                    }
                }
            }
        }

        Dialog {
            id: deleteAssetConfirmDialog
            objectName: "deleteAssetConfirmDialog"
            title: isPdf ? qsTr("Delete Attachment") : qsTr("Delete Image")
            modal: true
            anchors.centerIn: parent
            width: Math.min(410, parent ? parent.width - 32 : 410)
            height: Math.min(delAssetCol.implicitHeight + delAssetFooter.implicitHeight + 76, parent ? parent.height - 32 : 280)
            padding: 16
            header: UiDialogHeader { title: deleteAssetConfirmDialog.title }

            Material.theme: theme.isDark ? Material.Dark : Material.Light
            Material.accent: theme.accent
            Material.roundedScale: theme.radius

            property string targetRelPath: ""
            property string targetFileName: ""
            property string targetFileUrl: ""
            property bool isPdf: false

            function openForAsset(asset) {
                if (!asset || !asset.relativePath)
                    return;
                targetRelPath = asset.relativePath;
                targetFileName = asset.fileName || asset.relativePath;
                targetFileUrl = asset.fileUrl || "";
                isPdf = !!asset.isPdf;
                open();
                cancelDelAssetBtn.forceActiveFocus();
            }

            background: Rectangle {
                color: theme.surface
                border.color: theme.leatherEnabled ? theme.leatherEdge : theme.border
                border.width: 1
                radius: theme.leatherEnabled ? 6 : Math.max(theme.radius, 12)
            }

            contentItem: RowLayout {
                id: delAssetCol
                spacing: 12

                Rectangle {
                    Layout.preferredWidth: 68
                    Layout.preferredHeight: 52
                    visible: !deleteAssetConfirmDialog.isPdf && deleteAssetConfirmDialog.targetFileUrl !== ""
                    radius: 4
                    color: theme.surfaceElevated
                    border.color: theme.border
                    border.width: 1
                    clip: true

                    Image {
                        anchors.fill: parent
                        anchors.margins: 2
                        source: deleteAssetConfirmDialog.targetFileUrl
                        fillMode: Image.PreserveAspectCrop
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Are you sure you want to delete \"%1\"?")
                                  .arg(deleteAssetConfirmDialog.targetFileName)
                        color: theme.foreground
                        font.pixelSize: 12
                        font.bold: true
                        wrapMode: Text.Wrap
                    }

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("This removes it from this entry and deletes the file from the Assets folder. This cannot be undone.")
                        color: theme.muted
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }
                }
            }

            footer: Item {
                implicitHeight: delAssetFooter.implicitHeight + 20

                RowLayout {
                    id: delAssetFooter
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 20
                    anchors.topMargin: 4
                    anchors.bottomMargin: 14
                    spacing: 8

                    Item { Layout.fillWidth: true }

                    UiButton {
                        id: cancelDelAssetBtn
                        text: qsTr("Cancel")
                        onClicked: deleteAssetConfirmDialog.close()
                    }

                    Rectangle {
                        id: confirmDeleteAssetBtn
                        objectName: "confirmDeleteAssetBtn"
                        Layout.preferredWidth: confirmDelAssetLbl.implicitWidth + 24
                        Layout.preferredHeight: 30
                        radius: theme.leatherEnabled ? 4 : Math.max(theme.radius, 8)
                        color: confirmDelAssetHover.hovered ? theme.dangerHover : theme.danger

                        Text {
                            id: confirmDelAssetLbl
                            anchors.centerIn: parent
                            text: qsTr("Delete")
                            color: theme.dangerForeground
                            font.pixelSize: 12
                            font.bold: true
                        }

                        HoverHandler { id: confirmDelAssetHover }
                        TapHandler {
                            onTapped: {
                                backend.deleteAsset(deleteAssetConfirmDialog.targetRelPath);
                                deleteAssetConfirmDialog.close();
                            }
                        }
                    }
                }
            }
        }

        Component.onCompleted: {
            if (backend.needsDataRootSetup)
                setupStorageDialog.open();
        }
    }
}
