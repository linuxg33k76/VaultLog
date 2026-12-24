import QtQuick

Item {
    id: hdr
    property string title: ""
    implicitHeight: titleText.implicitHeight + 20

    Text {
        id: titleText
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 18
        anchors.rightMargin: 18
        text: hdr.title
        color: theme.foreground
        font.pixelSize: 14
        font.family: theme.leatherEnabled ? theme.uiFontFamily : ""
        font.letterSpacing: theme.leatherEnabled ? 0.6 : 0
        font.bold: true
        elide: Text.ElideRight
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: theme.leatherEnabled ? theme.leatherEdge : theme.border
    }
}
