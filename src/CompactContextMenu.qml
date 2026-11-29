import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Popup {
    id: popup
    padding: 6
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property var items: [] // [{ action, text, enabled, destructive }]
    signal actionTriggered(string action)

    function openAt(globalX, globalY, containerWidth, containerHeight) {
        var w = Math.max(176, menuCol.implicitWidth + 12);
        var h = menuCol.implicitHeight + 12;
        x = Math.max(6, Math.min(globalX, containerWidth - w - 6));
        y = Math.max(6, Math.min(globalY, containerHeight - h - 6));
        open();
    }

    background: Rectangle {
        color: theme.surface
        border.color: theme.border
        border.width: 1
        radius: Math.max(theme.radius, 6)
    }

    contentItem: ColumnLayout {
        id: menuCol
        spacing: 2

        Repeater {
            model: popup.items
            delegate: Item {
                required property var modelData
                readonly property bool isSep: modelData.action === "separator"
                readonly property bool isEnabled: modelData.enabled !== false
                Layout.fillWidth: true
                implicitWidth: isSep ? 160 : Math.max(164, itemText.implicitWidth + 18)
                implicitHeight: isSep ? 7 : 26

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    height: 1
                    color: theme.border
                    visible: parent.isSep
                }

                Rectangle {
                    anchors.fill: parent
                    visible: !parent.isSep
                    radius: Math.min(4, Math.max(theme.radius, 2))
                    color: (parent.isEnabled && rowHover.hovered)
                           ? (modelData.destructive ? "#d85a4e" : theme.surfaceElevated)
                           : "transparent"
                    opacity: parent.isEnabled ? 1.0 : 0.4

                    Text {
                        id: itemText
                        anchors.fill: parent
                        anchors.leftMargin: 9
                        anchors.rightMargin: 9
                        verticalAlignment: Text.AlignVCenter
                        text: modelData.text || ""
                        color: (modelData.destructive && rowHover.hovered)
                               ? "white"
                               : (modelData.destructive ? "#ff7a69" : theme.foreground)
                        font.pixelSize: 12
                    }

                    HoverHandler { id: rowHover }
                    TapHandler {
                        enabled: parent.parent.isEnabled
                        onTapped: {
                            popup.actionTriggered(modelData.action);
                            popup.close();
                        }
                    }
                }
            }
        }
    }
}
