import QtQuick

// Vertical stitched-leather spine gutter between Timeline and Entry pages,
// with selectable binding hardware ("bands" or "rings") and an accent ribbon bookmark.
Item {
    id: root
    property string spineStyle: theme.spineStyle // "bands" or "rings"
    property bool journaledToday: false
    property bool ribbonVisible: true

    implicitWidth: 22

    // Recessed center fold shading
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, 0.30) }
            GradientStop { position: 0.25; color: Qt.darker(theme.leatherDark, 1.25) }
            GradientStop { position: 0.50; color: Qt.darker(theme.leatherDark, 1.65) }
            GradientStop { position: 0.75; color: Qt.darker(theme.leatherDark, 1.25) }
            GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.30) }
        }
    }

    // Center fold seam line
    Rectangle {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        width: 1
        color: Qt.rgba(0, 0, 0, 0.65)
    }

    // Subtle highlight edges bordering both pages
    Rectangle {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        width: 1
        color: Qt.rgba(0, 0, 0, 0.45)
    }
    Rectangle {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        width: 1
        color: Qt.rgba(0, 0, 0, 0.45)
    }

    // Holotape magnetic cassette window mode
    Item {
        anchors.fill: parent
        visible: theme.isHolotape

        // Recessed smoked bay
        Rectangle {
            anchors.fill: parent
            anchors.leftMargin: 2
            anchors.rightMargin: 2
            color: theme.spineShadow
            border.width: 1
            border.color: theme.leatherEdge
        }

        // Magnetic tape strip running between reels
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.topMargin: 24
            anchors.bottomMargin: 24
            width: 3
            color: theme.spineBand
            opacity: 0.9
        }

        // Tape meter index ticks along right edge
        Repeater {
            model: 12
            delegate: Rectangle {
                required property int index
                x: parent.width - 6
                y: 26 + index * ((parent.height - 52) / 11)
                width: index % 3 === 0 ? 4 : 2
                height: 1
                color: theme.accent
                opacity: index % 3 === 0 ? 0.72 : 0.32
            }
        }

        // Two cassette sprocket reels
        Repeater {
            model: [0.22, 0.78]
            delegate: Rectangle {
                required property real modelData
                anchors.horizontalCenter: parent.horizontalCenter
                y: Math.round(parent.height * modelData) - 7
                width: 14
                height: 14
                radius: 7
                color: theme.spineReel
                border.width: 1.5
                border.color: theme.accent

                Rectangle {
                    anchors.centerIn: parent
                    width: 6
                    height: 6
                    radius: 3
                    color: theme.spineReelCore
                    border.width: 0.8
                    border.color: theme.muted
                }
            }
        }

        // Subtle REC indicator LED near top
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 9
            width: 6
            height: 6
            radius: 3
            color: root.journaledToday ? theme.success : theme.accent
            opacity: root.journaledToday ? 0.95 : 0.65
        }
    }

    // Option 1: Stitched leather binding bands (4 straps)
    Repeater {
        model: (!theme.isHolotape && root.spineStyle === "bands") ? [0.16, 0.39, 0.62, 0.85] : []
        delegate: Item {
            required property real modelData
            anchors.left: parent.left
            anchors.right: parent.right
            y: Math.round(root.height * modelData) - 8
            height: 16

            Rectangle {
                anchors.fill: parent
                anchors.leftMargin: 1
                anchors.rightMargin: 1
                radius: 2
                gradient: Gradient {
                    GradientStop { position: 0.0; color: Qt.lighter(theme.leatherEdge, 1.15) }
                    GradientStop { position: 0.5; color: theme.leatherDark }
                    GradientStop { position: 1.0; color: Qt.darker(theme.leatherDark, 1.4) }
                }
                border.width: 1
                border.color: Qt.rgba(0, 0, 0, 0.55)
            }

            // Two brass tack rivets per strap
            Rectangle {
                x: 4
                anchors.verticalCenter: parent.verticalCenter
                width: 4
                height: 4
                radius: 2
                color: theme.brass
                border.width: 0.5
                border.color: theme.brassShadow
            }
            Rectangle {
                x: parent.width - 8
                anchors.verticalCenter: parent.verticalCenter
                width: 4
                height: 4
                radius: 2
                color: theme.brass
                border.width: 0.5
                border.color: theme.brassShadow
            }

            // Stitch ticks along top/bottom of strap
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 2
                width: 6
                height: 1
                color: theme.stitchColor
                opacity: 0.7
            }
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                y: parent.height - 3
                width: 6
                height: 1
                color: theme.stitchColor
                opacity: 0.7
            }
        }
    }

    // Option 2: Brass 3-ring binder clasps
    Repeater {
        model: (!theme.isHolotape && root.spineStyle === "rings") ? [0.22, 0.50, 0.78] : []
        delegate: Item {
            required property real modelData
            anchors.left: parent.left
            anchors.right: parent.right
            y: Math.round(root.height * modelData) - 10
            height: 20

            // Punched hole shadow left & right
            Rectangle {
                x: 2
                anchors.verticalCenter: parent.verticalCenter
                width: 5
                height: 5
                radius: 2.5
                color: Qt.rgba(0, 0, 0, 0.75)
            }
            Rectangle {
                x: parent.width - 7
                anchors.verticalCenter: parent.verticalCenter
                width: 5
                height: 5
                radius: 2.5
                color: Qt.rgba(0, 0, 0, 0.75)
            }

            // Metallic brass ring bar
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 3
                anchors.rightMargin: 3
                anchors.verticalCenter: parent.verticalCenter
                height: 6
                radius: 3
                gradient: Gradient {
                    GradientStop { position: 0.0; color: theme.brassHighlight }
                    GradientStop { position: 0.45; color: theme.brass }
                    GradientStop { position: 1.0; color: theme.brassShadow }
                }
                border.width: 0.6
                border.color: theme.brassShadow
            }
        }
    }

    // Accent ribbon bookmark anchored at the top edge
    Canvas {
        id: ribbon
        visible: root.ribbonVisible && !theme.isHolotape
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        width: 8
        height: root.journaledToday ? 58 : 42
        opacity: root.journaledToday ? 0.96 : 0.72
        z: 5
        onHeightChanged: requestPaint()
        Connections {
            target: theme
            function onChanged() { ribbon.requestPaint(); }
        }
        onPaint: {
            var ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            var w = width;
            var h = height;

            ctx.beginPath();
            ctx.moveTo(0, 0);
            ctx.lineTo(w, 0);
            ctx.lineTo(w, h);
            ctx.lineTo(w / 2, h - 7);
            ctx.lineTo(0, h);
            ctx.closePath();

            var g = ctx.createLinearGradient(0, 0, w, 0);
            g.addColorStop(0.0, Qt.darker(theme.accent, 1.35));
            g.addColorStop(0.5, theme.accent);
            g.addColorStop(1.0, Qt.darker(theme.accent, 1.35));
            ctx.fillStyle = g;
            ctx.fill();

            ctx.strokeStyle = Qt.rgba(0, 0, 0, 0.35);
            ctx.lineWidth = 0.8;
            ctx.stroke();
        }
    }
}
