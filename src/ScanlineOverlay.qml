import QtQuick

// Subtle CRT horizontal scanline overlay and soft inner vignette (adapted from PipMark).
// Completely non-interactive so it never interferes with selection or scrolling.
Item {
    id: root
    property bool active: true

    visible: active
    enabled: false

    Canvas {
        id: scanCanvas
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            if (width <= 0 || height <= 0)
                return;

            ctx.fillStyle = "rgba(0, 0, 0, 0.11)";
            for (var y = 0; y < height; y += 3)
                ctx.fillRect(0, y, width, 1);
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.width: 2
        border.color: Qt.rgba(0, 0, 0, 0.25)
    }
}
