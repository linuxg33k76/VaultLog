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
    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
    font.letterSpacing: theme.leatherEnabled ? 0.4 : 0
    font.weight: highlighted ? Font.DemiBold : Font.Medium

    contentItem: Text {
        text: control.text
        font: control.font
        opacity: control.enabled ? 1.0 : 0.45
        color: {
            if (control.highlighted)
                return theme.accentForeground;
            if (theme.leatherEnabled && control.hovered && control.enabled)
                return theme.accent;
            return theme.foreground;
        }
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: theme.leatherEnabled ? 4 : Math.max(theme.radius, 8)
        border.width: control.activeFocus ? 2 : (control.flat ? (theme.leatherEnabled && control.hovered && control.enabled ? 1 : 0) : 1)
        border.color: control.activeFocus
                      ? theme.accent
                      : (control.highlighted
                         ? (theme.leatherEnabled ? theme.brassHighlight : "transparent")
                         : (control.hovered && control.enabled
                            ? theme.accent
                            : (theme.leatherEnabled ? theme.leatherEdge : theme.border)))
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
        Behavior on color { ColorAnimation { duration: theme.motionFast } }
    }
}
