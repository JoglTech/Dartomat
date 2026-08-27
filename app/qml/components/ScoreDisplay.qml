import QtQuick
import QtQuick.Controls
Rectangle {
    id: root
    width: 200
    height: 80
    radius: 12
    color: colors.cardBg
    border.color: colors.cardEdge
    property int score: 0
    property string label: "Score"
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 4
        Label { text: label; color: colors.textMuted; font.pixelSize: fonts.smallSize; horizontalAlignment: Text.AlignHCenter; Layout.fillWidth: true }
        Label { text: score; color: theme.primaryColor; font.bold: true; font.pixelSize: fonts.headingSize; horizontalAlignment: Text.AlignHCenter; Layout.fillWidth: true }
    }
}
