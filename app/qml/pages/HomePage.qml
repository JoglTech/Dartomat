import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat.theme
ColumnLayout {
    spacing: 24
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 200
        radius: 24
        color: colors.cardBg
        border.color: colors.cardEdge
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 24
            spacing: 16
            Label { text: "Dartomat"; color: colors.textStrong; font.pixelSize: fonts.titleSize; font.bold: true; horizontalAlignment: Text.AlignHCenter; Layout.fillWidth: true }
            Label { text: "Smart Dart Scoring System"; color: colors.textMuted; font.pixelSize: fonts.bodySize; horizontalAlignment: Text.AlignHCenter; Layout.fillWidth: true }
        }
    }
    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 16
        rowSpacing: 16
        Button {
            text: "New Game"
            Layout.fillWidth: true
            onClicked: console.log("New Game clicked")
            background: Rectangle { radius: 12; color: theme.primaryColor }
            contentItem: Label { text: parent.text; color: "#04131b"; font.bold: true; font.pixelSize: fonts.bodySize; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        }
        Button {
            text: "Players"
            Layout.fillWidth: true
            onClicked: console.log("Players clicked")
            background: Rectangle { radius: 12; color: colors.cardBg; border.color: colors.cardEdge }
            contentItem: Label { text: parent.text; color: colors.textStrong; font.bold: true; font.pixelSize: fonts.bodySize; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        }
        Button {
            text: "Statistics"
            Layout.fillWidth: true
            onClicked: console.log("Statistics clicked")
            background: Rectangle { radius: 12; color: colors.cardBg; border.color: colors.cardEdge }
            contentItem: Label { text: parent.text; color: colors.textStrong; font.bold: true; font.pixelSize: fonts.bodySize; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        }
        Button {
            text: "Settings"
            Layout.fillWidth: true
            onClicked: console.log("Settings clicked")
            background: Rectangle { radius: 12; color: colors.cardBg; border.color: colors.cardEdge }
            contentItem: Label { text: parent.text; color: colors.textStrong; font.bold: true; font.pixelSize: fonts.bodySize; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        }
    }
}
