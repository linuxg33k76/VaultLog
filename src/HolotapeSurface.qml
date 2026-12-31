import QtQuick

// Procedural retro Fallout-inspired Holotape cassette chassis surface
// with matte olive-gunmetal casing, molded grip ribs, slotted screws, and amber label stripe.
Item {
    id: root
    property color baseColor: theme.holotapeBase
    property color edgeColor: theme.holotapeEdge
    property color labelColor: theme.accent
    property real cornerRadius: 8
    property bool showLabelStripe: false
    property bool showScrews: true
    property bool showRibs: true

    Rectangle {
        id: shell
        anchors.fill: parent
        radius: root.cornerRadius
        border.width: 1
        border.color: root.edgeColor
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.lighter(root.baseColor, 1.14) }
            GradientStop { position: 0.5; color: root.baseColor }
            GradientStop { position: 1.0; color: Qt.darker(root.baseColor, 1.18) }
        }
        clip: true

        // Top inner specular rim highlight
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.topMargin: 1
            anchors.leftMargin: root.cornerRadius
            anchors.rightMargin: root.cornerRadius
            height: 1
            color: Qt.rgba(1, 1, 1, 0.11)
        }

        // Bottom inner shadow lip
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottomMargin: 1
            anchors.leftMargin: root.cornerRadius
            anchors.rightMargin: root.cornerRadius
            height: 1
            color: Qt.rgba(0, 0, 0, 0.42)
        }

        // Classic amber Holotape label band (subtle top trim)
        Rectangle {
            visible: root.showLabelStripe
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.topMargin: 3
            anchors.leftMargin: 22
            anchors.rightMargin: 22
            height: 3
            radius: 1
            color: root.labelColor
            opacity: 0.82
        }

        // Molded cassette texture ribs
        Canvas {
            id: ribsCanvas
            anchors.fill: parent
            anchors.margins: 2
            visible: root.showRibs
            opacity: 0.24
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onPaint: {
                var ctx = getContext("2d");
                ctx.clearRect(0, 0, width, height);
                // Subtle horizontal brushed housing lines along outer edges
                ctx.fillStyle = "rgba(0,0,0,0.45)";
                for (var y = 10; y < height - 8; y += 6) {
                    ctx.fillRect(0, y, 5, 1);
                    ctx.fillRect(width - 5, y, 5, 1);
                }
                ctx.fillStyle = "rgba(255,255,255,0.08)";
                for (var y2 = 11; y2 < height - 8; y2 += 6) {
                    ctx.fillRect(0, y2, 5, 1);
                    ctx.fillRect(width - 5, y2, 5, 1);
                }
                // Faint corner chamfer hatch ticks
                ctx.strokeStyle = "rgba(255,255,255,0.05)";
                ctx.lineWidth = 1;
                ctx.strokeRect(4.5, 4.5, width - 9, height - 9);
            }
        }

        // Four corner slotted housing screws
        Repeater {
            model: root.showScrews ? [
                { lx: true, ty: true, angle: 35 },
                { lx: false, ty: true, angle: -25 },
                { lx: true, ty: false, angle: -50 },
                { lx: false, ty: false, angle: 18 }
            ] : []
            delegate: Rectangle {
                required property var modelData
                width: 8
                height: 8
                radius: 4
                x: modelData.lx ? 6 : parent.width - 14
                y: modelData.ty ? 6 : parent.height - 14
                color: theme.holotapeScrew
                border.width: 1
                border.color: Qt.rgba(0, 0, 0, 0.7)

                Rectangle {
                    anchors.centerIn: parent
                    width: 6
                    height: 1.2
                    rotation: parent.modelData.angle
                    color: Qt.rgba(0, 0, 0, 0.8)
                }
                Rectangle {
                    anchors.centerIn: parent
                    width: 5
                    height: 0.6
                    rotation: parent.modelData.angle
                    anchors.verticalCenterOffset: 0.8
                    color: Qt.rgba(255, 255, 255, 0.16)
                }
            }
        }
    }
}
