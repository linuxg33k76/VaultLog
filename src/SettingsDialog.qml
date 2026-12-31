import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: dialog
    title: qsTr("Settings")
    modal: true
    anchors.centerIn: parent
    width: Math.min(560, parent ? parent.width - 40 : 560)
    height: Math.min(600, parent ? parent.height - 40 : 600)
    padding: 16
    header: UiDialogHeader { title: dialog.title }

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    background: Rectangle {
        color: theme.surface
        border.color: theme.leatherEnabled ? theme.leatherEdge : theme.border
        border.width: 1
        radius: theme.leatherEnabled ? 6 : Math.max(theme.radius, 12)
    }

    contentItem: ScrollView {
        id: settingsScroll
        clip: true
        contentWidth: availableWidth
        rightPadding: 14

        ScrollBar.vertical: ScrollBar {
            id: settingsScrollBar
            parent: settingsScroll
            x: settingsScroll.width - width
            y: settingsScroll.topPadding
            height: settingsScroll.availableHeight
            policy: settingsScroll.contentHeight > settingsScroll.availableHeight ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
            width: 8
            padding: 1
            contentItem: Rectangle {
                implicitWidth: 6
                radius: 3
                color: settingsScrollBar.pressed ? theme.accent : (settingsScrollBar.hovered ? theme.foreground : theme.muted)
                opacity: settingsScrollBar.pressed || settingsScrollBar.hovered ? 0.9 : 0.45
            }
            background: Item {}
        }

        WheelHandler {
            target: null
            orientation: Qt.Vertical
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            blocking: true
            onWheel: function(event) {
                var f = settingsScroll.contentItem;
                if (!f)
                    return;
                var maxY = Math.max(0, f.contentHeight - f.height);
                if (maxY <= 0)
                    return;
                var dy = (event.pixelDelta && event.pixelDelta.y !== 0)
                         ? event.pixelDelta.y * backend.scrollSpeed
                         : (event.angleDelta.y / 120.0) * 60.0 * backend.scrollSpeed;
                if (dy === 0)
                    return;
                f.cancelFlick();
                f.contentY = Math.max(0, Math.min(maxY, f.contentY - dy));
                event.accepted = true;
            }
        }

        ColumnLayout {
            width: settingsScroll.availableWidth
            spacing: 12

            Label {
                text: qsTr("Data Storage Location")
                color: theme.foreground
                font.bold: true
                font.pixelSize: 12
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                UiTextField {
                    id: rootField
                    Layout.fillWidth: true
                    text: backend.dataRoot
                    placeholderText: qsTr("Path to journal root folder (or cloud sync folder)")
                    onEditingFinished: backend.dataRoot = text
                }

                UiButton {
                    text: qsTr("Browse...")
                    onClicked: backend.chooseDataRoot()
                }
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("Layout: <Root>/<Journal>/<YYYY>/<MM>/YYYY-MM-DD-NN.md + Assets/")
                color: theme.muted
                font.pixelSize: 11
                wrapMode: Text.Wrap
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

            Label {
                text: qsTr("Appearance & Theme")
                color: theme.foreground
                font.bold: true
                font.pixelSize: 12
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    text: qsTr("Theme:")
                    color: theme.muted
                    font.pixelSize: 11
                }

                UiComboBox {
                    id: themeBox
                    Layout.fillWidth: true
                    model: [
                        { id: "omarchy", label: qsTr("Omarchy (Follow System Live)") },
                        { id: "field-folio", label: qsTr("Field Folio (Leather & Brass)") },
                        { id: "holotape", label: qsTr("Holotape (Retro Cassette)") },
                        { id: "dayone-dark", label: qsTr("DayOne Dark") },
                        { id: "dayone-light", label: qsTr("DayOne Light") },
                        { id: "sepia", label: qsTr("Sepia Paper") },
                        { id: "nord", label: qsTr("Nord") }
                    ]
                    textRole: "label"
                    valueRole: "id"
                    currentIndex: {
                        for (var i = 0; i < model.length; ++i) {
                            if (model[i].id === theme.preset) return i;
                        }
                        return 0;
                    }
                    onActivated: backend.setThemePreset(currentValue)
                }
            }

            UiSwitch {
                visible: !theme.isHolotape
                text: qsTr("Leather cover, stitching & spine")
                checked: theme.leatherEnabled
                onToggled: backend.setLeatherEnabled(checked)
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                visible: theme.leatherEnabled

                Label {
                    text: qsTr("Page surface:")
                    color: theme.muted
                    font.pixelSize: 11
                    Layout.preferredWidth: 110
                }

                UiButton {
                    text: qsTr("CRT Slate")
                    highlighted: theme.pageMode === "slate"
                    flat: theme.pageMode !== "slate"
                    font.pixelSize: 11
                    onClicked: backend.setPageMode("slate")
                }

                UiButton {
                    text: qsTr("Archival Paper")
                    highlighted: theme.pageMode === "paper"
                    flat: theme.pageMode !== "paper"
                    font.pixelSize: 11
                    onClicked: backend.setPageMode("paper")
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                visible: theme.leatherEnabled && !theme.isHolotape

                Label {
                    text: qsTr("Spine binding:")
                    color: theme.muted
                    font.pixelSize: 11
                    Layout.preferredWidth: 110
                }

                UiButton {
                    text: qsTr("Stitched Bands")
                    highlighted: theme.spineStyle === "bands"
                    flat: theme.spineStyle !== "bands"
                    font.pixelSize: 11
                    onClicked: backend.setSpineStyle("bands")
                }

                UiButton {
                    text: qsTr("Brass Rings")
                    highlighted: theme.spineStyle === "rings"
                    flat: theme.spineStyle !== "rings"
                    font.pixelSize: 11
                    onClicked: backend.setSpineStyle("rings")
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    text: qsTr("Editor font:")
                    color: theme.muted
                    font.pixelSize: 11
                    Layout.preferredWidth: 110
                }

                UiButton {
                    text: qsTr("Auto")
                    highlighted: theme.editorFontStyle === "auto"
                    flat: theme.editorFontStyle !== "auto"
                    font.pixelSize: 11
                    onClicked: backend.setEditorFontStyle("auto")
                }

                UiButton {
                    text: qsTr("Serif")
                    highlighted: theme.editorFontStyle === "serif"
                    flat: theme.editorFontStyle !== "serif"
                    font.pixelSize: 11
                    onClicked: backend.setEditorFontStyle("serif")
                }

                UiButton {
                    text: qsTr("Mono")
                    highlighted: theme.editorFontStyle === "mono"
                    flat: theme.editorFontStyle !== "mono"
                    font.pixelSize: 11
                    onClicked: backend.setEditorFontStyle("mono")
                }
            }

            UiSwitch {
                visible: theme.leatherEnabled
                enabled: theme.pageMode === "slate"
                text: qsTr("Subtle CRT scanlines (Slate mode)")
                checked: theme.scanlinesEnabled
                onToggled: backend.setScanlinesEnabled(checked)
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Label {
                    text: qsTr("Scroll speed: %1x").arg(scrollSpeedSlider.value.toFixed(2).replace(/\.?0+$/, ""))
                    color: theme.muted
                    font.pixelSize: 11
                    Layout.preferredWidth: 160
                }

                Slider {
                    id: scrollSpeedSlider
                    Layout.fillWidth: true
                    from: 0.5
                    to: 5.0
                    stepSize: 0.25
                    value: backend.scrollSpeed
                    onMoved: backend.scrollSpeed = value
                }

                UiButton {
                    flat: true
                    implicitHeight: 26
                    leftPadding: 8
                    rightPadding: 8
                    text: qsTr("Reset")
                    font.pixelSize: 11
                    enabled: Math.abs(backend.scrollSpeed - 2.5) > 0.01
                    onClicked: backend.scrollSpeed = 2.5
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

            Label {
                text: qsTr("Image Compression & Weather")
                color: theme.foreground
                font.bold: true
                font.pixelSize: 12
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Label {
                    text: qsTr("Max image size (px): %1").arg(dimSlider.value)
                    color: theme.muted
                    font.pixelSize: 11
                    Layout.preferredWidth: 160
                }
                Slider {
                    id: dimSlider
                    Layout.fillWidth: true
                    from: 800
                    to: 3840
                    stepSize: 160
                    value: backend.maxImageDimension
                    onMoved: backend.maxImageDimension = Math.round(value)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Label {
                    text: qsTr("JPEG quality: %1%").arg(qualSlider.value)
                    color: theme.muted
                    font.pixelSize: 11
                    Layout.preferredWidth: 160
                }
                Slider {
                    id: qualSlider
                    Layout.fillWidth: true
                    from: 50
                    to: 95
                    stepSize: 5
                    value: backend.jpegQuality
                    onMoved: backend.jpegQuality = Math.round(value)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Label {
                    text: qsTr("Temperature unit:")
                    color: theme.muted
                    font.pixelSize: 11
                    Layout.preferredWidth: 160
                }

                UiButton {
                    text: "°C (Celsius)"
                    highlighted: backend.temperatureUnit === "C"
                    flat: backend.temperatureUnit !== "C"
                    font.pixelSize: 11
                    onClicked: backend.temperatureUnit = "C"
                }

                UiButton {
                    text: "°F (Fahrenheit)"
                    highlighted: backend.temperatureUnit === "F"
                    flat: backend.temperatureUnit !== "F"
                    font.pixelSize: 11
                    onClicked: backend.temperatureUnit = "F"
                }
            }

            UiSwitch {
                text: qsTr("Auto-detect weather on new entries")
                checked: backend.autoFetchWeather
                onToggled: backend.autoFetchWeather = checked
            }

            UiSwitch {
                text: qsTr("Auto-detect fresh location on new entries")
                checked: backend.autoDetectLocation
                onToggled: backend.autoDetectLocation = checked
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                visible: backend.defaultLocation !== ""

                Label {
                    Layout.fillWidth: true
                    text: backend.autoDetectLocation
                          ? qsTr("Fallback location (used offline): %1").arg(backend.defaultLocation)
                          : qsTr("Pinned default location: %1").arg(backend.defaultLocation)
                    color: theme.muted
                    font.pixelSize: 11
                    wrapMode: Text.Wrap
                }

                UiButton {
                    flat: true
                    implicitHeight: 26
                    leftPadding: 8
                    rightPadding: 8
                    text: qsTr("Clear")
                    font.pixelSize: 11
                    onClicked: backend.clearDefaultLocation()
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

            Label {
                text: qsTr("Spelling, Grammar & Personal Dictionary")
                color: theme.foreground
                font.bold: true
                font.pixelSize: 12
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 16

                UiSwitch {
                    text: qsTr("Spell checking")
                    checked: backend.spellCheckEnabled
                    onToggled: backend.spellCheckEnabled = checked
                }

                UiSwitch {
                    text: qsTr("Grammar checking")
                    checked: backend.grammarCheckEnabled
                    onToggled: backend.grammarCheckEnabled = checked
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    text: qsTr("Dictionary:")
                    color: theme.muted
                    font.pixelSize: 11
                }

                UiComboBox {
                    Layout.fillWidth: true
                    enabled: backend.availableDictionaries.length > 0
                    model: backend.availableDictionaries
                    currentIndex: Math.max(0, backend.availableDictionaries.indexOf(backend.currentDictionary))
                    onActivated: backend.setCurrentDictionary(currentText)
                }

                UiButton {
                    text: backend.downloadingDictionary ? qsTr("Downloading...") : qsTr("Download en_US")
                    visible: !backend.hasSpellDictionary
                    enabled: !backend.downloadingDictionary
                    onClicked: backend.downloadEnUsDictionary()
                }

                UiButton {
                    flat: true
                    text: qsTr("Reset Grammar")
                    onClicked: backend.resetIgnoredGrammarRules()
                }
            }

            Label {
                Layout.fillWidth: true
                visible: !backend.hasSpellDictionary
                text: qsTr("No Hunspell dictionary found in /usr/share/hunspell or ~/.local/share/hunspell. Install hunspell-en_us or click Download en_US.")
                color: theme.muted
                font.pixelSize: 11
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                UiTextField {
                    id: newDictWordField
                    Layout.fillWidth: true
                    placeholderText: qsTr("Add word to personal dictionary (e.g. Omarchy)...")
                    onAccepted: {
                        if (backend.addWordToPersonalDictionary(text))
                            text = "";
                    }
                }

                UiButton {
                    text: qsTr("Add Word")
                    enabled: newDictWordField.text.trim().length > 0
                    onClicked: {
                        if (backend.addWordToPersonalDictionary(newDictWordField.text))
                            newDictWordField.text = "";
                    }
                }

                UiButton {
                    flat: true
                    text: qsTr("Clear")
                    enabled: backend.personalDictionaryWords.length > 0
                    onClicked: backend.clearPersonalDictionary()
                }
            }

            Flow {
                Layout.fillWidth: true
                spacing: 6
                visible: backend.personalDictionaryWords.length > 0

                Repeater {
                    model: backend.personalDictionaryWords
                    delegate: Rectangle {
                        required property string modelData
                        width: dictWordRow.implicitWidth + 14
                        height: 24
                        radius: Math.max(theme.radius, 7)
                        color: theme.surfaceElevated

                        RowLayout {
                            id: dictWordRow
                            anchors.centerIn: parent
                            spacing: 6
                            Text {
                                text: modelData
                                color: theme.foreground
                                font.pixelSize: 11
                            }
                            Text {
                                text: "×"
                                color: theme.muted
                                font.pixelSize: 12
                                TapHandler { onTapped: backend.removeWordFromPersonalDictionary(modelData) }
                            }
                        }
                    }
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

            Label {
                text: qsTr("Daily Reminder Notifications")
                color: theme.foreground
                font.bold: true
                font.pixelSize: 12
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                UiSwitch {
                    text: qsTr("Remind daily at")
                    checked: backend.reminderEnabled
                    onToggled: backend.reminderEnabled = checked
                }

                UiTextField {
                    Layout.preferredWidth: 84
                    text: backend.reminderTime
                    placeholderText: "20:00"
                    onEditingFinished: backend.reminderTime = text
                }

                Item { Layout.fillWidth: true }

                UiButton {
                    text: qsTr("Test Notification")
                    onClicked: backend.sendTestNotification()
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

            Label {
                text: qsTr("Syncthing (Multi-Workstation Sync)")
                color: theme.foreground
                font.bold: true
                font.pixelSize: 12
            }

            Label {
                Layout.fillWidth: true
                text: backend.syncthingStatusSummary
                color: backend.conflictCount > 0 ? theme.warning : (backend.syncthingDetected ? theme.success : theme.muted)
                font.pixelSize: 11
                font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                UiButton {
                    text: backend.hasStignore ? qsTr("Update .stignore") : qsTr("Create .stignore")
                    onClicked: backend.writeSyncthingIgnore()
                }

                UiButton {
                    text: qsTr("Reload Folder")
                    onClicked: backend.reload()
                }

                UiButton {
                    visible: backend.conflictCount > 0
                    highlighted: true
                    text: qsTr("View Conflict (%1)").arg(backend.conflictCount)
                    onClicked: {
                        backend.selectNextConflict();
                        dialog.close();
                    }
                }

                Item { Layout.fillWidth: true }

                UiButton {
                    id: setupGuideToggle
                    flat: true
                    property bool expanded: false
                    text: expanded ? qsTr("Hide Setup Guide ▴") : qsTr("Setup Guide ▾")
                    font.pixelSize: 11
                    onClicked: expanded = !expanded
                }
            }

            // Collapsible Syncthing Setup Guide card
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: setupGuideCol.implicitHeight + 20
                visible: setupGuideToggle.expanded
                radius: theme.leatherEnabled ? 5 : Math.max(theme.radius, 8)
                color: theme.isDark ? Qt.darker(theme.surfaceElevated, 1.15) : theme.background
                border.color: theme.leatherEnabled ? theme.leatherEdge : theme.border
                border.width: 1

                ColumnLayout {
                    id: setupGuideCol
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 6

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Quick Setup (Arch / Omarchy Linux)")
                        color: theme.leatherEnabled ? theme.brassHighlight : theme.foreground
                        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                        font.bold: true
                        font.pixelSize: 11
                    }

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("1. Install and start Syncthing on each workstation:")
                        color: theme.muted
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: cmdRow.implicitHeight + 10
                        radius: theme.leatherEnabled ? 3 : 6
                        color: theme.surface
                        border.color: theme.border
                        border.width: 1

                        RowLayout {
                            id: cmdRow
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 6
                            spacing: 6

                            TextEdit {
                                id: syncthingCmdText
                                Layout.fillWidth: true
                                readOnly: true
                                selectByMouse: true
                                text: "sudo pacman -S syncthing\nsystemctl --user enable --now syncthing"
                                color: theme.foreground
                                font.family: theme.uiFontFamily
                                font.pixelSize: 11
                                wrapMode: TextEdit.NoWrap
                            }

                            UiButton {
                                implicitHeight: 26
                                text: qsTr("Copy")
                                font.pixelSize: 11
                                onClicked: backend.copyToClipboard(syncthingCmdText.text)
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("2. Open the Syncthing web UI at http://127.0.0.1:8384 (or add a remote device ID to link your other workstation).")
                        color: theme.muted
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("3. Share your VaultLog folder across both devices:\n    %1").arg(backend.dataRoot)
                        color: theme.muted
                        font.pixelSize: 11
                        wrapMode: Text.WrapAnywhere
                    }

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("4. Click \"Create .stignore\" above so temporary export files and OS metadata are ignored. VaultLog auto-reloads incoming edits and flags any .sync-conflict-* copies.")
                        color: theme.muted
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                visible: !setupGuideToggle.expanded
                text: qsTr("Share your primary journal folder between workstations with Syncthing. VaultLog auto-reloads incoming changes and preserves unsaved edits.")
                color: theme.muted
                font.pixelSize: 11
                wrapMode: Text.Wrap
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

            Label {
                text: qsTr("Cloud Sync (rclone)")
                color: theme.foreground
                font.bold: true
                font.pixelSize: 12
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                UiTextField {
                    id: rcloneField
                    Layout.fillWidth: true
                    text: backend.rcloneRemote
                    placeholderText: qsTr("Remote path (e.g. gdrive:MyJournal or dropbox:Journal)")
                    onEditingFinished: backend.rcloneRemote = text
                }

                UiButton {
                    text: qsTr("Push")
                    enabled: backend.rclone.available && !backend.rclone.syncing && rcloneField.text.trim().length > 0
                    onClicked: {
                        backend.rcloneRemote = rcloneField.text;
                        backend.triggerRclonePush();
                    }
                }

                UiButton {
                    text: qsTr("Pull")
                    enabled: backend.rclone.available && !backend.rclone.syncing && rcloneField.text.trim().length > 0
                    onClicked: {
                        backend.rcloneRemote = rcloneField.text;
                        backend.triggerRclonePull();
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                text: backend.rclone.remotes.length > 0
                          ? qsTr("Configured rclone remotes: %1").arg(backend.rclone.remotes.join(", "))
                          : backend.rclone.statusText
                color: theme.muted
                font.pixelSize: 11
                wrapMode: Text.Wrap
            }
        }
    }

    footer: Item {
        implicitHeight: settingsFooterCol.implicitHeight + 16

        ColumnLayout {
            id: settingsFooterCol
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            anchors.topMargin: 0
            anchors.bottomMargin: 12
            spacing: 10

            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.border }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                UiButton {
                    highlighted: true
                    text: qsTr("Done")
                    onClicked: dialog.close()
                }
            }
        }
    }
}
