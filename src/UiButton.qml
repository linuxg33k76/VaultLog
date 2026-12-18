import QtQuick
import QtQuick.Controls

Button {
    id: control
    implicitWidth: Math.max(64, contentItem.implicitWidth + leftPadding + rightPadding)
    implicitHeight: 30
    leftPadding: 12
    rightPadding: 12
    topPadding: 0
    bottomPadding: 0
    topInset: 0
    bottomInset: 0
    leftInset: 0
    rightInset: 0
    font.pixelSize: 12
    font.weight: highlighted ? Font.DemiBold : Font.Medium

    contentItem: Text {
        text: control.text
        font: control.font
        opacity: control.enabled ? 1.0 : 0.45
        color: control.highlighted
               ? theme.accentForeground
               : (control.flat && control.hovered ? theme.foreground : theme.foreground)
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Math.max(theme.radius, 8)
        border.width: control.flat ? 0 : 1
        border.color: control.highlighted
                      ? "transparent"
                      : (control.hovered && control.enabled ? theme.accent : theme.border)
        color: {
            if (!control.enabled)
                return control.flat ? "transparent" : theme.surfaceElevated;
            if (control.highlighted) {
                if (control.down) return Qt.darker(theme.accent, 1.15);
                if (control.hovered) return Qt.lighter(theme.accent, 1.08);
                return theme.accent;
            }
            if (control.flat) {
                if (control.down) return Qt.darker(theme.surfaceElevated, 1.08);
                if (control.hovered) return theme.surfaceElevated;
                return "transparent";
            }
            if (control.down) return Qt.darker(theme.surfaceElevated, 1.12);
            if (control.hovered) return Qt.lighter(theme.surfaceElevated, 1.10);
            return theme.surfaceElevated;
        }
        opacity: control.enabled ? 1.0 : 0.5
        Behavior on color { ColorAnimation { duration: 100 } }
    }
}
