import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat.theme
ColumnLayout {
    spacing: 16
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 80
        radius: 16
        color: colors.cardBg
        border.color: colors.cardEdge
        RowLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 16
            Label { text: "Players"; color: colors.textStrong; font.bold: true; font.pixelSize: fonts.headingSize; Layout.fillWidth: true }
        }
    }
    ListView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        model: ["Player 1", "Player 2", "Player 3"]
        delegate: Rectangle {
            width: parent.width
            height: 60
            radius: 12
            color: colors.cardBg
            border.color: colors.cardEdge
            RowLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 16
                Label { text: modelData; color: colors.textStrong; font.pixelSize: fonts.bodySize; Layout.fillWidth: true }
            }
        }
        spacing: 8
    }
}
