import QtQuick
import QtQuick.Controls

TextField {
    id: control
    implicitHeight: 32
    leftPadding: 10
    rightPadding: 10
    topPadding: 5
    bottomPadding: 5
    topInset: 0
    bottomInset: 0
    font.pixelSize: 12
    color: control.enabled ? theme.foreground : theme.muted
    placeholderTextColor: theme.muted
    selectionColor: theme.accent
    selectedTextColor: theme.accentForeground
    verticalAlignment: TextInput.AlignVCenter
    selectByMouse: true

    background: Rectangle {
        radius: Math.max(theme.radius, 8)
        color: theme.isDark ? Qt.darker(theme.surfaceElevated, 1.06) : theme.background
        border.width: control.activeFocus ? 1.5 : 1
        border.color: control.activeFocus ? theme.accent : (control.hovered ? theme.muted : theme.border)
        opacity: control.enabled ? 1.0 : 0.55
        Behavior on border.color { ColorAnimation { duration: 100 } }
    }
}
