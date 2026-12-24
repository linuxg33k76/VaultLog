import QtQuick
import QtQuick.Controls

ComboBox {
    id: control
    implicitHeight: 32
    leftPadding: 10
    rightPadding: 26
    topPadding: 4
    bottomPadding: 4
    topInset: 0
    bottomInset: 0
    font.pixelSize: 12
    font.family: theme.leatherEnabled ? theme.uiFontFamily : ""

    delegate: ItemDelegate {
        id: comboDelegate
        required property var modelData
        required property int index
        readonly property string itemLabel: {
            if (typeof modelData === "string")
                return modelData;
            if (modelData && control.textRole !== "" && modelData[control.textRole] !== undefined)
                return String(modelData[control.textRole]);
            return modelData !== undefined && modelData !== null ? String(modelData) : "";
        }

        width: ListView.view ? ListView.view.width : control.width - 8
        implicitHeight: 28
        leftPadding: 10
        rightPadding: 10
        highlighted: control.highlightedIndex === index

        contentItem: Text {
            text: comboDelegate.itemLabel
            font.pixelSize: 12
            font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
            font.weight: comboDelegate.highlighted ? Font.Medium : Font.Normal
            color: comboDelegate.highlighted ? theme.accentForeground : theme.foreground
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        background: Rectangle {
            radius: theme.leatherEnabled ? 4 : Math.max(theme.radius, 6)
            color: comboDelegate.highlighted
                   ? theme.accent
                   : (comboDelegate.hovered ? theme.surfaceElevated : "transparent")
        }
    }

    indicator: Text {
        x: control.width - width - 10
        y: control.topPadding + (control.availableHeight - height) / 2
        text: "▾"
        font.pixelSize: 11
        color: control.enabled ? theme.muted : theme.border
    }

    contentItem: Text {
        leftPadding: 2
        rightPadding: 4
        text: control.displayText
        font: control.font
        color: control.enabled ? theme.foreground : theme.muted
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        implicitWidth: 140
        implicitHeight: 32
        radius: theme.leatherEnabled ? 4 : Math.max(theme.radius, 8)
        color: control.hovered && control.enabled ? Qt.lighter(theme.surfaceElevated, 1.06) : theme.surfaceElevated
        border.width: control.activeFocus || control.pressed ? 1.5 : 1
        border.color: control.activeFocus || control.pressed
                      ? theme.accent
                      : (theme.leatherEnabled ? theme.leatherEdge : theme.border)
        opacity: control.enabled ? 1.0 : 0.55
    }

    popup: Popup {
        y: control.height + 4
        width: control.width
        implicitHeight: Math.min(260, contentItem.implicitHeight + 8)
        padding: 4

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            boundsBehavior: Flickable.StopAtBounds
            spacing: 2
        }

        background: Rectangle {
            color: theme.surface
            border.color: theme.leatherEnabled ? theme.leatherEdge : theme.border
            border.width: 1
            radius: theme.leatherEnabled ? 5 : Math.max(theme.radius, 10)
        }
    }
}
