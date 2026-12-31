import QtQuick
import QtQuick.Controls

TextField {
    id: control
    property bool pageSurfaceStyle: false

    implicitHeight: 32
    leftPadding: 10
    rightPadding: 10
    topPadding: 5
    bottomPadding: 5
    topInset: 0
    bottomInset: 0
    font.pixelSize: 12
    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
    color: control.enabled
           ? (control.pageSurfaceStyle ? theme.pageInk : theme.foreground)
           : (control.pageSurfaceStyle ? theme.pageMuted : theme.muted)
    placeholderTextColor: control.text.length > 0
                          ? "transparent"
                          : (control.pageSurfaceStyle ? theme.pageMuted : theme.muted)
    selectionColor: control.pageSurfaceStyle ? theme.pageAccent : theme.accent
    selectedTextColor: control.pageSurfaceStyle ? theme.pageSelectedText : theme.accentForeground
    verticalAlignment: TextInput.AlignVCenter
    selectByMouse: true

    background: Rectangle {
        radius: theme.leatherEnabled ? 4 : Math.max(theme.radius, 8)
        color: control.pageSurfaceStyle
               ? (theme.isPaperMode ? Qt.lighter(theme.pageSurface, 1.04) : Qt.darker(theme.pageSurface, 1.08))
               : (theme.isDark ? Qt.darker(theme.surfaceElevated, 1.06) : theme.background)
        border.width: control.activeFocus ? 1.5 : 1
        border.color: control.activeFocus
                      ? (control.pageSurfaceStyle ? theme.pageAccent : theme.accent)
                      : (control.hovered
                         ? (control.pageSurfaceStyle ? theme.pageMuted : theme.muted)
                         : (control.pageSurfaceStyle
                            ? theme.pageBorder
                            : (theme.leatherEnabled ? theme.leatherEdge : theme.border)))
        opacity: control.enabled ? 1.0 : 0.55
        Behavior on border.color { ColorAnimation { duration: theme.motionFast } }
    }
}
