import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: dialog
    title: qsTr("Entry Details & Metadata")
    modal: true
    anchors.centerIn: parent
    width: Math.min(500, parent ? parent.width - 32 : 500)
    height: Math.min(metaCol.implicitHeight + 76, parent ? parent.height - 32 : 580)
    padding: 16
    header: UiDialogHeader { title: dialog.title }

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property string dateText: ""
    property string timeText: ""
    property string locationText: ""
    property double latVal: NaN
    property double lonVal: NaN
    property string weatherText: ""

    onAboutToShow: {
        dateText = backend.selectedDateInput;
        timeText = backend.selectedTimeInput;
        locationText = backend.selectedLocation;
        latVal = backend.selectedLatitude;
        lonVal = backend.selectedLongitude;
        weatherText = backend.selectedWeather;
        locSearchField.text = "";
    }

    background: Rectangle {
        color: theme.surface
        border.color: theme.border
        border.width: 1
        radius: Math.max(theme.radius, 12)
    }

    contentItem: ScrollView {
        clip: true
        contentWidth: availableWidth

        ColumnLayout {
            id: metaCol
            width: parent.width
            spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            UiTextField {
                id: dateField
                Layout.fillWidth: true
                placeholderText: qsTr("Date (YYYY-MM-DD)")
                text: dialog.dateText
                onTextChanged: dialog.dateText = text
            }

            UiTextField {
                id: timeField
                Layout.preferredWidth: 110
                placeholderText: qsTr("Time (HH:MM)")
                text: dialog.timeText
                onTextChanged: dialog.timeText = text
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Label {
                text: qsTr("Journal:")
                color: theme.muted
                font.pixelSize: 11
            }

            UiComboBox {
                id: journalBox
                Layout.fillWidth: true
                model: backend.journals
                currentIndex: Math.max(0, backend.journals.indexOf(backend.selectedJournal))
                onActivated: backend.moveEntryToJournal(currentText)
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            UiTextField {
                id: locationField
                Layout.fillWidth: true
                placeholderText: qsTr("Location name")
                text: dialog.locationText
                onTextChanged: dialog.locationText = text
            }

            UiButton {
                text: qsTr("Detect")
                enabled: !backend.isBusy
                onClicked: backend.detectLocationForEntry()
            }

            UiButton {
                text: qsTr("★ Favorite")
                enabled: dialog.locationText.trim().length > 0
                onClicked: backend.addFavoriteLocation(dialog.locationText, dialog.latVal, dialog.lonVal)
            }
        }

        // Favorite locations quick select
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4
            visible: backend.favoriteLocations.length > 0

            Label {
                text: qsTr("Favorites (click to apply):")
                color: theme.muted
                font.pixelSize: 11
            }

            Flow {
                Layout.fillWidth: true
                spacing: 6

                Repeater {
                    model: backend.favoriteLocations
                    delegate: Rectangle {
                        required property int index
                        required property var modelData
                        width: favRow.implicitWidth + 14
                        height: 24
                        radius: Math.max(theme.radius, 7)
                        color: theme.surfaceElevated
                        border.color: theme.border
                        border.width: 1

                        RowLayout {
                            id: favRow
                            anchors.centerIn: parent
                            spacing: 6
                            Text {
                                text: "★ " + modelData.label
                                color: theme.foreground
                                font.pixelSize: 11
                                TapHandler {
                                    onTapped: {
                                        dialog.locationText = modelData.label;
                                        dialog.latVal = modelData.latitude;
                                        dialog.lonVal = modelData.longitude;
                                        locationField.text = modelData.label;
                                        backend.applyFavoriteLocation(index);
                                    }
                                }
                            }
                            Text {
                                text: "×"
                                color: theme.muted
                                font.pixelSize: 12
                                TapHandler { onTapped: backend.removeFavoriteLocation(index) }
                            }
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            UiTextField {
                id: locSearchField
                Layout.fillWidth: true
                placeholderText: qsTr("Search city or place (OpenStreetMap)...")
                onAccepted: backend.searchLocations(text)
            }

            UiButton {
                text: qsTr("Search")
                enabled: !backend.isBusy && locSearchField.text.trim().length > 0
                onClicked: backend.searchLocations(locSearchField.text)
            }
        }

        ListView {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(120, count * 30)
            visible: count > 0
            clip: true
            model: backend.locationResults
            delegate: ItemDelegate {
                width: ListView.view.width
                height: 30
                text: modelData.label
                font.pixelSize: 11
                onClicked: {
                    dialog.locationText = modelData.label;
                    dialog.latVal = modelData.latitude;
                    dialog.lonVal = modelData.longitude;
                    locationField.text = modelData.label;
                    backend.updateLocation(modelData.label, modelData.latitude, modelData.longitude);
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            UiTextField {
                id: weatherField
                Layout.fillWidth: true
                placeholderText: qsTr("Weather (e.g. Clear, 15°C)")
                text: dialog.weatherText
                onTextChanged: dialog.weatherText = text
            }

            UiButton {
                text: qsTr("Fetch Weather")
                enabled: !backend.isBusy
                onClicked: backend.fetchWeatherForEntry()
            }
        }

        Label {
            Layout.fillWidth: true
            text: qsTr("Moon Phase: %1 %2 (%3% illuminated)")
                      .arg(backend.selectedMoonEmoji)
                      .arg(backend.selectedMoonPhase)
                      .arg(backend.selectedMoonIllumination)
            color: theme.muted
            font.pixelSize: 11
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            UiButton {
                text: qsTr("Close")
                onClicked: dialog.close()
            }
            UiButton {
                highlighted: true
                text: qsTr("Apply")
                onClicked: {
                    backend.updateLocation(dialog.locationText, dialog.latVal, dialog.lonVal);
                    backend.updateWeather(dialog.weatherText);
                    backend.updateDateTimeStrings(dialog.dateText, dialog.timeText);
                    dialog.close();
                }
            }
        }
        }
    }

    Connections {
        target: backend
        function onSelectionChanged() {
            if (dialog.visible) {
                dialog.locationText = backend.selectedLocation;
                dialog.latVal = backend.selectedLatitude;
                dialog.lonVal = backend.selectedLongitude;
                dialog.weatherText = backend.selectedWeather;
                locationField.text = backend.selectedLocation;
                weatherField.text = backend.selectedWeather;
            }
        }
    }
}
