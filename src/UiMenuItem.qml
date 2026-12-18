import QtQuick
import QtQuick.Controls

MenuItem {
    id: control
    implicitHeight: 26
    leftPadding: 10
    rightPadding: 10
    topPadding: 0
    bottomPadding: 0
    font.pixelSize: 11

    contentItem: Text {
        text: control.text
        font: control.font
        color: !control.enabled
               ? theme.muted
               : (control.highlighted ? theme.accentForeground : theme.foreground)
        opacity: control.enabled ? 1.0 : 0.5
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Math.max(theme.radius, 6)
        color: control.highlighted && control.enabled ? theme.accent : "transparent"
    }
}
