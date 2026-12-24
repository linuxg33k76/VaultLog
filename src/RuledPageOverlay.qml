import QtQuick

// Faint archival horizontal rules and left margin line for Paper page mode.
Item {
    id: root
    property bool active: false
    property real lineStep: 23.0
    property real topOffset: 24.0
    property real marginX: 16.0

    visible: active
    enabled: false

    Canvas {
        id: rulesCanvas
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onVisibleChanged: if (visible) requestPaint()
        Connections {
            target: theme
            function onChanged() { rulesCanvas.requestPaint(); }
        }
        onPaint: {
            var ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            if (width <= 0 || height <= 0)
                return;

            ctx.strokeStyle = theme.pageRule;
            ctx.globalAlpha = 0.65;
            ctx.lineWidth = 1;
            ctx.beginPath();
            for (var y = root.topOffset; y < height; y += root.lineStep) {
                var py = Math.floor(y) + 0.5;
                ctx.moveTo(0, py);
                ctx.lineTo(width, py);
            }
            ctx.stroke();

            // Delicate vertical margin rule
            ctx.strokeStyle = theme.pageMarginRule;
            ctx.globalAlpha = 0.32;
            ctx.beginPath();
            ctx.moveTo(Math.floor(root.marginX) + 0.5, 0);
            ctx.lineTo(Math.floor(root.marginX) + 0.5, height);
            ctx.stroke();
        }
    }
}
