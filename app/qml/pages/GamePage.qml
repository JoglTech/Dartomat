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
            Label { text: "Game: 501"; color: colors.textStrong; font.bold: true; font.pixelSize: fonts.headingSize }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 16
        ScoreDisplay { Layout.preferredWidth: 250; score: 501; label: "Remaining" }
        Dartboard { Layout.fillWidth: true }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        PlayerCard { playerName: "Player 1"; playerScore: 501; isActive: true; dartsThrown: 0; Layout.fillWidth: true }
        PlayerCard { playerName: "Player 2"; playerScore: 501; isActive: false; dartsThrown: 0; Layout.fillWidth: true }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        Button {
            text: "End Turn"
            Layout.fillWidth: true
            onClicked: console.log("End Turn clicked")
            background: Rectangle { radius: 12; color: theme.primaryColor }
            contentItem: Label { text: parent.text; color: "#04131b"; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        }
        Button {
            text: "Undo"
            Layout.fillWidth: true
            onClicked: console.log("Undo clicked")
            background: Rectangle { radius: 12; color: colors.cardBg; border.color: colors.cardEdge }
            contentItem: Label { text: parent.text; color: colors.textMuted; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        }
    }
}
