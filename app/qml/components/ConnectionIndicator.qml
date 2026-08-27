import QtQuick
import QtQuick.Controls
Rectangle {
    id: root
    width: 24
    height: 24
    radius: 12
    property bool connected: false
    color: connected ? theme.primaryColor : colors.textMuted
    Rectangle {
        width: 12
        height: 12
        radius: 6
        anchors.centerIn: parent
        color: connected ? "#031219" : colors.cardBg
    }
}
