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
        Label { text: "Settings"; color: colors.textStrong; font.bold: true; font.pixelSize: fonts.headingSize; anchors.centerIn: parent }
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 16
        Rectangle {
            Layout.fillWidth: true
            radius: 16
            color: colors.cardBg
            border.color: colors.cardEdge
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 12
                Label { text: "Game Settings"; color: colors.textStrong; font.bold: true; font.pixelSize: fonts.bodySize; Layout.fillWidth: true }
            }
        }
        Button {
            text: "Save Settings"
            Layout.fillWidth: true
            onClicked: console.log("Save Settings clicked")
            background: Rectangle { radius: 12; color: theme.primaryColor }
            contentItem: Label { text: parent.text; color: "#04131b"; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        }
    }
}
