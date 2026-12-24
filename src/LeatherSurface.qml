import QtQuick

// Procedural oiled-leather surface with subtle pebble grain, optional inset
// saddle-stitching, and beveled brass corner protectors.
Item {
    id: root
    property color baseColor: theme.leatherDark
    property color edgeColor: theme.leatherEdge
    property color stitchColor: theme.stitchColor
    property bool showGrain: true
    property bool showStitching: false
    property bool showBrassCorners: false
    property int cornerRadius: 10
    property int stitchInset: 5
    property bool clipToBounds: true

    clip: clipToBounds

    // Base leather sheen gradient
    Rectangle {
        anchors.fill: parent
        radius: root.cornerRadius
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.lighter(root.baseColor, 1.12) }
            GradientStop { position: 0.35; color: root.baseColor }
            GradientStop { position: 1.0; color: Qt.darker(root.baseColor, 1.18) }
        }
        border.width: 1
        border.color: Qt.rgba(root.edgeColor.r, root.edgeColor.g, root.edgeColor.b, 0.55)
    }

    // Subtle deterministic leather pebble grain
    Canvas {
        id: grainCanvas
        anchors.fill: parent
        visible: root.showGrain && width > 0 && height > 0
        opacity: 0.14
        enabled: false
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            if (width <= 0 || height <= 0)
                return;

            var seed = 0x51A7F010;
            function nextRand() {
                seed = (seed * 1664525 + 1013904223) & 0x7fffffff;
                return seed / 0x7fffffff;
            }

            // Paint a sparse pebbled stipple across the surface
            var step = 5;
            for (var y = 1; y < height; y += step) {
                for (var x = 1; x < width; x += step) {
                    var r = nextRand();
                    if (r < 0.36) {
                        var jx = x + (nextRand() - 0.5) * 3.0;
                        var jy = y + (nextRand() - 0.5) * 3.0;
                        var sz = 1.0 + nextRand() * 1.8;
                        ctx.fillStyle = (r < 0.18) ? "rgba(0,0,0,0.45)" : "rgba(255,235,205,0.22)";
                        ctx.fillRect(jx, jy, sz, sz);
                    }
                }
            }
        }
    }

    // Inset dashed saddle stitching
    Canvas {
        id: stitchCanvas
        anchors.fill: parent
        visible: root.showStitching && width > 16 && height > 16
        enabled: false
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onVisibleChanged: if (visible) requestPaint()
        Connections {
            target: root
            function onStitchColorChanged() { stitchCanvas.requestPaint(); }
            function onCornerRadiusChanged() { stitchCanvas.requestPaint(); }
            function onStitchInsetChanged() { stitchCanvas.requestPaint(); }
        }
        onPaint: {
            var ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            var ins = root.stitchInset;
            var w = width - ins * 2;
            var h = height - ins * 2;
            var r = Math.max(2, root.cornerRadius - ins + 2);
            if (w <= 4 || h <= 4)
                return;

            ctx.beginPath();
            ctx.moveTo(ins + r, ins);
            ctx.lineTo(ins + w - r, ins);
            ctx.quadraticCurveTo(ins + w, ins, ins + w, ins + r);
            ctx.lineTo(ins + w, ins + h - r);
            ctx.quadraticCurveTo(ins + w, ins + h, ins + w - r, ins + h);
            ctx.lineTo(ins + r, ins + h);
            ctx.quadraticCurveTo(ins, ins + h, ins, ins + h - r);
            ctx.lineTo(ins, ins + r);
            ctx.quadraticCurveTo(ins, ins, ins + r, ins);
            ctx.closePath();

            ctx.strokeStyle = root.stitchColor;
            ctx.globalAlpha = 0.62;
            ctx.lineWidth = 1.1;
            ctx.setLineDash([5, 4]);
            ctx.stroke();
            ctx.setLineDash([]);
        }
    }

    // Beveled brass corner brackets + tiny rivets
    Canvas {
        id: brassCanvas
        anchors.fill: parent
        visible: root.showBrassCorners && width > 40 && height > 40
        enabled: false
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            var sz = 16;

            function drawCorner(ox, oy, sx, sy) {
                ctx.save();
                ctx.translate(ox, oy);
                ctx.scale(sx, sy);

                var grad = ctx.createLinearGradient(0, 0, sz, sz);
                grad.addColorStop(0.0, theme.brassHighlight);
                grad.addColorStop(0.5, theme.brass);
                grad.addColorStop(1.0, theme.brassShadow);

                ctx.beginPath();
                ctx.moveTo(0, 0);
                ctx.lineTo(sz, 0);
                ctx.lineTo(sz, 4);
                ctx.lineTo(4, sz);
                ctx.lineTo(0, sz);
                ctx.closePath();
                ctx.fillStyle = grad;
                ctx.globalAlpha = 0.90;
                ctx.fill();

                ctx.strokeStyle = theme.brassShadow;
                ctx.lineWidth = 0.8;
                ctx.stroke();

                // Tiny rivet
                ctx.beginPath();
                ctx.arc(4.2, 4.2, 1.4, 0, Math.PI * 2);
                ctx.fillStyle = theme.brassHighlight;
                ctx.fill();
                ctx.strokeStyle = theme.brassShadow;
                ctx.lineWidth = 0.6;
                ctx.stroke();

                ctx.restore();
            }

            drawCorner(0, 0, 1, 1);
            drawCorner(width, 0, -1, 1);
            drawCorner(0, height, 1, -1);
            drawCorner(width, height, -1, -1);
        }
    }
}
