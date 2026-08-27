import QtQuick
import QtQuick.Controls
Rectangle {
    id: root
    width: 200
    height: 120
    radius: 16
    color: colors.cardBg
    border.color: colors.cardEdge
    property string playerName: "Player"
    property int playerScore: 0
    property bool isActive: false
    property int dartsThrown: 0
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Label { text: playerName; color: isActive ? theme.primaryColor : colors.textStrong; font.bold: true; font.pixelSize: fonts.bodySize; Layout.fillWidth: true }
        }
        Label { text: "Score: " + playerScore; color: colors.textMuted; font.pixelSize: fonts.smallSize; Layout.fillWidth: true }
        Label { text: "Darts: " + dartsThrown; color: colors.textMuted; font.pixelSize: fonts.smallSize; Layout.fillWidth: true }
    }
}
