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
        Label { text: "Statistics"; color: colors.textStrong; font.bold: true; font.pixelSize: fonts.headingSize; anchors.centerIn: parent }
    }
    GridLayout {
        Layout.fillWidth: true
        columns: 3
        columnSpacing: 12
        rowSpacing: 12
        ScoreDisplay { score: 0; label: "Total Games" }
        ScoreDisplay { score: 0; label: "Total Wins" }
        ScoreDisplay { score: 0; label: "Avg Score" }
    }
}
