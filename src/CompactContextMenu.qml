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
        border.color: theme.leatherEnabled ? theme.leatherEdge : theme.border
        border.width: 1
        radius: theme.leatherEnabled ? 5 : Math.max(theme.radius, 10)
    }

    contentItem: ColumnLayout {
        id: menuCol
        spacing: 2

        Repeater {
            model: popup.items
            delegate: Item {
                id: menuItemRoot
                required property var modelData
                readonly property bool isSep: modelData.action === "separator"
                readonly property bool isEnabled: modelData.enabled !== false
                Layout.fillWidth: true
                implicitWidth: isSep ? 150 : Math.max(154, itemText.implicitWidth + 18)
                implicitHeight: isSep ? 7 : 24

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    height: 1
                    color: theme.border
                    visible: menuItemRoot.isSep
                }

                Rectangle {
                    anchors.fill: parent
                    visible: !menuItemRoot.isSep
                    radius: theme.leatherEnabled ? 4 : Math.max(theme.radius, 6)
                    color: (menuItemRoot.isEnabled && rowHover.hovered)
                           ? (menuItemRoot.modelData.destructive ? theme.danger : theme.surfaceElevated)
                           : "transparent"
                    opacity: menuItemRoot.isEnabled ? 1.0 : 0.4

                    Text {
                        id: itemText
                        anchors.fill: parent
                        anchors.leftMargin: 9
                        anchors.rightMargin: 9
                        verticalAlignment: Text.AlignVCenter
                        text: menuItemRoot.modelData.text || ""
                        color: (menuItemRoot.modelData.destructive && rowHover.hovered)
                               ? "white"
                               : (menuItemRoot.modelData.destructive ? theme.danger : theme.foreground)
                        font.pixelSize: 11
                        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
                    }

                    HoverHandler { id: rowHover }
                    TapHandler {
                        enabled: menuItemRoot.isEnabled
                        onTapped: {
                            popup.actionTriggered(menuItemRoot.modelData.action);
                            popup.close();
                        }
                    }
                }
            }
        }
    }
}
