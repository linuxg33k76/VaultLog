import QtQuick
import QtQuick.Controls

Menu {
    id: control
    padding: 4

    background: Rectangle {
        implicitWidth: 175
        color: theme.surface
        border.color: theme.border
        border.width: 1
        radius: Math.max(theme.radius, 10)
    }
}
