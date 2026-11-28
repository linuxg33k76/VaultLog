import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: dialog
    title: qsTr("Settings")
    modal: true
    anchors.centerIn: parent
    width: Math.min(580, parent ? parent.width - 40 : 580)
    height: Math.min(620, parent ? parent.height - 40 : 620)

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    background: Rectangle {
        color: theme.surface
        border.color: theme.border
        border.width: 1
        radius: Math.max(theme.radius, 6)
    }

    contentItem: ScrollView {
        clip: true
        contentWidth: availableWidth

        ColumnLayout {
            width: parent.width
            spacing: 14

            Label {
                text: qsTr("Data Storage Location")
                color: theme.foreground
                font.bold: true
                font.pixelSize: 13
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                TextField {
                    id: rootField
                    Layout.fillWidth: true
                    text: backend.dataRoot
                    placeholderText: qsTr("Path to journal root folder (or cloud sync folder)")
                    onEditingFinished: backend.dataRoot = text
                }

                Button {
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
                font.pixelSize: 13
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    text: qsTr("Theme:")
                    color: theme.muted
                    font.pixelSize: 12
                }

                ComboBox {
                    id: themeBox
                    Layout.fillWidth: true
                    model: [
                        { id: "omarchy", label: qsTr("Omarchy (Follow System Live)") },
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

            Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

            Label {
                text: qsTr("Image Compression & Weather")
                color: theme.foreground
                font.bold: true
                font.pixelSize: 13
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Label {
                    text: qsTr("Max image size (px): %1").arg(dimSlider.value)
                    color: theme.muted
                    font.pixelSize: 12
                    Layout.preferredWidth: 170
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
                    font.pixelSize: 12
                    Layout.preferredWidth: 170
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
                spacing: 12

                Label {
                    text: qsTr("Temperature unit:")
                    color: theme.muted
                    font.pixelSize: 12
                    Layout.preferredWidth: 170
                }

                Button {
                    text: "°C (Celsius)"
                    highlighted: backend.temperatureUnit === "C"
                    flat: backend.temperatureUnit !== "C"
                    font.pixelSize: 11
                    onClicked: backend.temperatureUnit = "C"
                }

                Button {
                    text: "°F (Fahrenheit)"
                    highlighted: backend.temperatureUnit === "F"
                    flat: backend.temperatureUnit !== "F"
                    font.pixelSize: 11
                    onClicked: backend.temperatureUnit = "F"
                }
            }

            Switch {
                text: qsTr("Auto-detect location & weather on new entries")
                checked: backend.autoFetchWeather
                onToggled: backend.autoFetchWeather = checked
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

            Label {
                text: qsTr("Spelling, Grammar & Personal Dictionary")
                color: theme.foreground
                font.bold: true
                font.pixelSize: 13
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 16

                Switch {
                    text: qsTr("Spell checking")
                    checked: backend.spellCheckEnabled
                    onToggled: backend.spellCheckEnabled = checked
                }

                Switch {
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
                    font.pixelSize: 12
                }

                ComboBox {
                    Layout.fillWidth: true
                    enabled: backend.availableDictionaries.length > 0
                    model: backend.availableDictionaries
                    currentIndex: Math.max(0, backend.availableDictionaries.indexOf(backend.currentDictionary))
                    onActivated: backend.setCurrentDictionary(currentText)
                }

                Button {
                    text: backend.downloadingDictionary ? qsTr("Downloading...") : qsTr("Download en_US")
                    visible: !backend.hasSpellDictionary
                    enabled: !backend.downloadingDictionary
                    onClicked: backend.downloadEnUsDictionary()
                }

                Button {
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

                TextField {
                    id: newDictWordField
                    Layout.fillWidth: true
                    placeholderText: qsTr("Add word to personal dictionary (e.g. Omarchy)...")
                    onAccepted: {
                        if (backend.addWordToPersonalDictionary(text))
                            text = "";
                    }
                }

                Button {
                    text: qsTr("Add Word")
                    enabled: newDictWordField.text.trim().length > 0
                    onClicked: {
                        if (backend.addWordToPersonalDictionary(newDictWordField.text))
                            newDictWordField.text = "";
                    }
                }

                Button {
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
                        radius: Math.min(4, Math.max(theme.radius, 2))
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
                font.pixelSize: 13
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Switch {
                    text: qsTr("Remind daily at")
                    checked: backend.reminderEnabled
                    onToggled: backend.reminderEnabled = checked
                }

                TextField {
                    Layout.preferredWidth: 90
                    text: backend.reminderTime
                    placeholderText: "20:00"
                    onEditingFinished: backend.reminderTime = text
                }

                Item { Layout.fillWidth: true }

                Button {
                    text: qsTr("Test Notification")
                    onClicked: backend.sendTestNotification()
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

            Label {
                text: qsTr("Cloud Sync (rclone)")
                color: theme.foreground
                font.bold: true
                font.pixelSize: 13
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                TextField {
                    id: rcloneField
                    Layout.fillWidth: true
                    text: backend.rcloneRemote
                    placeholderText: qsTr("Remote path (e.g. gdrive:MyJournal or dropbox:Journal)")
                    onEditingFinished: backend.rcloneRemote = text
                }

                Button {
                    text: qsTr("Push")
                    enabled: backend.rclone.available && !backend.rclone.syncing && rcloneField.text.trim().length > 0
                    onClicked: {
                        backend.rcloneRemote = rcloneField.text;
                        backend.triggerRclonePush();
                    }
                }

                Button {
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

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button {
                    highlighted: true
                    text: qsTr("Done")
                    onClicked: dialog.close()
                }
            }
        }
    }
}
