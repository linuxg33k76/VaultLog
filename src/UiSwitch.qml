import QtQuick
import QtQuick.Controls

Switch {
    id: control
    implicitHeight: 26
    leftPadding: 0
    rightPadding: 0
    spacing: 8
    font.pixelSize: 12
    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""

    indicator: Rectangle {
        implicitWidth: 34
        implicitHeight: 18
        x: control.leftPadding
        y: parent.height / 2 - height / 2
        radius: theme.leatherEnabled ? 4 : 9
        color: control.checked ? theme.accent : theme.surfaceElevated
        border.width: control.activeFocus ? 2 : 1
        border.color: (control.checked || control.activeFocus) ? theme.accent : (theme.leatherEnabled ? theme.leatherEdge : theme.border)

        Rectangle {
            x: control.checked ? parent.width - width - 2 : 2
            y: (parent.height - height) / 2
            width: 14
            height: 14
            radius: theme.leatherEnabled ? 2 : 7
            color: control.checked ? theme.accentForeground : (theme.leatherEnabled ? theme.brass : theme.muted)
            Behavior on x { NumberAnimation { duration: theme.motionFast; easing.type: Easing.OutCubic } }
        }
    }

    contentItem: Text {
        text: control.text
        font: control.font
        color: control.enabled ? theme.foreground : theme.muted
        verticalAlignment: Text.AlignVCenter
        leftPadding: control.indicator.width + control.spacing
    }
}
