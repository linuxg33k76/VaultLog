import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: mapRoot
    signal openEntryRequested(string entryId)

    property int zoom: 3
    property double centerLat: 39.5
    property double centerLon: -98.35
    property var selectedPin: null

    readonly property int tileSize: 256
    readonly property int worldTiles: Math.pow(2, zoom)
    readonly property double worldSize: tileSize * worldTiles

    function lonToWorldX(lon) {
        return ((lon + 180.0) / 360.0) * worldSize;
    }

    function latToWorldY(lat) {
        var clamped = Math.max(-85.0511, Math.min(85.0511, lat));
        var rad = clamped * Math.PI / 180.0;
        return (1.0 - Math.log(Math.tan(rad) + 1.0 / Math.cos(rad)) / Math.PI) / 2.0 * worldSize;
    }

    function worldXToLon(wx) {
        return (wx / worldSize) * 360.0 - 180.0;
    }

    function worldYToLat(wy) {
        var n = Math.PI - 2.0 * Math.PI * (wy / worldSize);
        return (180.0 / Math.PI) * Math.atan(0.5 * (Math.exp(n) - Math.exp(-n)));
    }

    function fitAllPins() {
        var pins = backend.mapEntries;
        if (!pins || pins.length === 0)
            return;
        if (pins.length === 1) {
            centerLat = pins[0].latitude;
            centerLon = pins[0].longitude;
            zoom = 10;
            selectedPin = pins[0];
            return;
        }
        var minLat = 90, maxLat = -90, minLon = 180, maxLon = -180;
        for (var i = 0; i < pins.length; ++i) {
            minLat = Math.min(minLat, pins[i].latitude);
            maxLat = Math.max(maxLat, pins[i].latitude);
            minLon = Math.min(minLon, pins[i].longitude);
            maxLon = Math.max(maxLon, pins[i].longitude);
        }
        centerLat = (minLat + maxLat) / 2.0;
        centerLon = (minLon + maxLon) / 2.0;
        var span = Math.max(maxLat - minLat, maxLon - minLon);
        if (span < 0.05) zoom = 12;
        else if (span < 0.5) zoom = 9;
        else if (span < 3) zoom = 7;
        else if (span < 15) zoom = 5;
        else if (span < 45) zoom = 3;
        else zoom = 2;
    }

    Component.onCompleted: fitAllPins()

    Connections {
        target: backend
        function onLibraryChanged() {
            if (selectedPin) {
                var found = false;
                for (var i = 0; i < backend.mapEntries.length; ++i) {
                    if (backend.mapEntries[i].id === selectedPin.id) {
                        selectedPin = backend.mapEntries[i];
                        found = true;
                        break;
                    }
                }
                if (!found)
                    selectedPin = null;
            }
            if (!selectedPin && backend.mapEntries.length > 0)
                fitAllPins();
        }
    }

    Rectangle {
        id: viewport
        anchors.fill: parent
        color: "#151821"
        clip: true

        readonly property double centerWorldX: lonToWorldX(centerLon)
        readonly property double centerWorldY: latToWorldY(centerLat)
        readonly property int centerTileX: Math.floor(centerWorldX / tileSize)
        readonly property int centerTileY: Math.floor(centerWorldY / tileSize)
        readonly property int halfCols: Math.ceil(width / tileSize / 2) + 1
        readonly property int halfRows: Math.ceil(height / tileSize / 2) + 1

        // Slippy OSM Tiles
        Repeater {
            model: (viewport.halfCols * 2 + 1) * (viewport.halfRows * 2 + 1)
            delegate: Image {
                required property int index
                readonly property int cols: viewport.halfCols * 2 + 1
                readonly property int dx: (index % cols) - viewport.halfCols
                readonly property int dy: Math.floor(index / cols) - viewport.halfRows
                readonly property int tx: viewport.centerTileX + dx
                readonly property int ty: viewport.centerTileY + dy
                readonly property int wrappedX: ((tx % mapRoot.worldTiles) + mapRoot.worldTiles) % mapRoot.worldTiles
                readonly property bool validY: ty >= 0 && ty < mapRoot.worldTiles

                width: mapRoot.tileSize
                height: mapRoot.tileSize
                x: (mapRoot.width / 2) + (tx * mapRoot.tileSize - viewport.centerWorldX)
                y: (mapRoot.height / 2) + (ty * mapRoot.tileSize - viewport.centerWorldY)
                visible: validY
                asynchronous: true
                cache: true
                source: validY ? ("image://maptile/" + mapRoot.zoom + "/" + wrappedX + "/" + ty) : ""
            }
        }

        // Pan & Zoom interaction
        MouseArea {
            anchors.fill: parent
            preventStealing: true
            property real lastX: 0
            property real lastY: 0
            onPressed: function(mouse) {
                lastX = mouse.x;
                lastY = mouse.y;
            }
            onPositionChanged: function(mouse) {
                if (!(mouse.buttons & Qt.LeftButton))
                    return;
                var dx = mouse.x - lastX;
                var dy = mouse.y - lastY;
                lastX = mouse.x;
                lastY = mouse.y;
                var newWX = mapRoot.lonToWorldX(mapRoot.centerLon) - dx;
                var newWY = mapRoot.latToWorldY(mapRoot.centerLat) - dy;
                mapRoot.centerLon = Math.max(-180, Math.min(180, mapRoot.worldXToLon(newWX)));
                mapRoot.centerLat = Math.max(-85, Math.min(85, mapRoot.worldYToLat(newWY)));
            }
            onWheel: function(wheel) {
                if (wheel.angleDelta.y > 0 && mapRoot.zoom < 16)
                    mapRoot.zoom += 1;
                else if (wheel.angleDelta.y < 0 && mapRoot.zoom > 2)
                    mapRoot.zoom -= 1;
            }
            onClicked: mapRoot.selectedPin = null
        }

        // Entry Pins Layer
        Repeater {
            model: backend.mapEntries
            delegate: Item {
                required property var modelData
                readonly property double wx: mapRoot.lonToWorldX(modelData.longitude)
                readonly property double wy: mapRoot.latToWorldY(modelData.latitude)
                readonly property bool isActive: (mapRoot.selectedPin && mapRoot.selectedPin.id === modelData.id)
                                                 || modelData.id === backend.selectedId

                x: (mapRoot.width / 2) + (wx - viewport.centerWorldX) - width / 2
                y: (mapRoot.height / 2) + (wy - viewport.centerWorldY) - height
                width: isActive ? 30 : 24
                height: isActive ? 34 : 28
                z: isActive ? 10 : 1

                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: parent.top
                    width: parent.width
                    height: parent.width
                    radius: width / 2
                    color: isActive ? theme.accent : "#e05a47"
                    border.color: "white"
                    border.width: 2

                    Text {
                        anchors.centerIn: parent
                        text: modelData.moonEmoji || "📍"
                        font.pixelSize: isActive ? 13 : 10
                    }
                }

                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    width: 4
                    height: 8
                    color: isActive ? theme.accent : "#e05a47"
                }

                TapHandler {
                    onTapped: {
                        mapRoot.selectedPin = modelData;
                        backend.selectEntry(modelData.id);
                    }
                    onDoubleTapped: mapRoot.openEntryRequested(modelData.id)
                }
            }
        }

        // Empty map notice
        Rectangle {
            anchors.centerIn: parent
            width: Math.min(380, parent.width - 40)
            height: emptyCol.implicitHeight + 32
            radius: Math.max(theme.radius, 8)
            color: Qt.rgba(0.08, 0.09, 0.13, 0.92)
            border.color: theme.border
            border.width: 1
            visible: backend.mapEntries.length === 0

            ColumnLayout {
                id: emptyCol
                anchors.fill: parent
                anchors.margins: 16
                spacing: 6

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "🗺️"
                    font.pixelSize: 28
                }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("No geotagged entries yet.\nUse Detect or Search in Entry Details to pin entries to the map.")
                    color: theme.foreground
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                }
            }
        }

        // Top-left Places Summary & Controls
        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 14
            width: topBarRow.implicitWidth + 20
            height: 36
            radius: Math.max(theme.radius, 6)
            color: Qt.rgba(0.09, 0.10, 0.14, 0.92)
            border.color: theme.border
            border.width: 1

            RowLayout {
                id: topBarRow
                anchors.centerIn: parent
                spacing: 10

                Text {
                    text: qsTr("🗺 %1 mapped entries").arg(backend.mapEntries.length)
                    color: theme.foreground
                    font.pixelSize: 12
                    font.bold: true
                }

                Rectangle {
                    width: fitTxt.implicitWidth + 16
                    height: 24
                    radius: Math.min(4, Math.max(theme.radius, 2))
                    color: theme.surfaceElevated

                    Text {
                        id: fitTxt
                        anchors.centerIn: parent
                        text: qsTr("Fit All")
                        color: theme.accent
                        font.pixelSize: 11
                        font.bold: true
                    }
                    TapHandler { onTapped: mapRoot.fitAllPins() }
                }
            }
        }

        // Top-right Zoom Controls
        ColumnLayout {
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 14
            spacing: 4

            Rectangle {
                width: 34
                height: 34
                radius: Math.min(6, Math.max(theme.radius, 3))
                color: Qt.rgba(0.09, 0.10, 0.14, 0.92)
                border.color: theme.border
                border.width: 1
                Text { anchors.centerIn: parent; text: "+"; color: theme.foreground; font.pixelSize: 16; font.bold: true }
                TapHandler { onTapped: if (mapRoot.zoom < 16) mapRoot.zoom += 1 }
            }

            Rectangle {
                width: 34
                height: 34
                radius: Math.min(6, Math.max(theme.radius, 3))
                color: Qt.rgba(0.09, 0.10, 0.14, 0.92)
                border.color: theme.border
                border.width: 1
                Text { anchors.centerIn: parent; text: "−"; color: theme.foreground; font.pixelSize: 16; font.bold: true }
                TapHandler { onTapped: if (mapRoot.zoom > 2) mapRoot.zoom -= 1 }
            }
        }

        // Bottom Callout Card for Selected Pin
        Rectangle {
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            anchors.margins: 14
            width: Math.min(420, parent.width - 28)
            height: pinCol.implicitHeight + 24
            radius: Math.max(theme.radius, 8)
            color: theme.surface
            border.color: theme.accent
            border.width: 1
            visible: mapRoot.selectedPin !== null

            RowLayout {
                id: pinCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12

                Rectangle {
                    Layout.preferredWidth: 56
                    Layout.preferredHeight: 56
                    radius: Math.min(6, Math.max(theme.radius, 2))
                    color: theme.surfaceElevated
                    clip: true
                    visible: !!(mapRoot.selectedPin && mapRoot.selectedPin.thumbnailUrl)

                    Image {
                        anchors.fill: parent
                        source: (mapRoot.selectedPin && mapRoot.selectedPin.thumbnailUrl) ? mapRoot.selectedPin.thumbnailUrl : ""
                        fillMode: Image.PreserveAspectCrop
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Text {
                        Layout.fillWidth: true
                        text: mapRoot.selectedPin ? mapRoot.selectedPin.title : ""
                        color: theme.foreground
                        font.pixelSize: 13
                        font.bold: true
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        text: mapRoot.selectedPin ? (mapRoot.selectedPin.dateText + " · " + mapRoot.selectedPin.location) : ""
                        color: theme.muted
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        text: mapRoot.selectedPin ? (mapRoot.selectedPin.weather || "") : ""
                        color: theme.muted
                        font.pixelSize: 11
                        visible: text !== ""
                    }
                }

                Button {
                    highlighted: true
                    text: qsTr("Open")
                    onClicked: {
                        if (mapRoot.selectedPin)
                            mapRoot.openEntryRequested(mapRoot.selectedPin.id);
                    }
                }
            }
        }
    }
}
