import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// One player's standing in the running match. `compact` is the narrow
// variant for the horizontal player strip on phones.
Rectangle {
    id: root

    property string name
    property int score
    property string scoreText
    property string detail
    // Out of the leg (Killer): shown faded.
    property bool out: false
    property int legsWon
    property int setsWon
    property bool showSets: false
    property bool active: false
    property bool compact: false
    // 3-dart averages of this leg and the match (X01); negative: none.
    property real legAverage: -1
    property real matchAverage: -1
    property int legDarts: 0
    property int matchDarts: 0
    readonly property string legAverageText: Theme.averageText(legAverage, legDarts)
    readonly property string matchAverageText: Theme.averageText(matchAverage, matchDarts)
    readonly property bool showAverages: legAverage >= 0

    implicitWidth: compact ? (showAverages ? 136 : 120) : 260
    implicitHeight: compact ? (showAverages ? 86 : 72) : (showAverages ? 86 : 72)
    radius: Theme.radius
    color: active ? Qt.alpha(Theme.colors.primary, Theme.colors.dark ? 0.18 : 0.08) : Theme.colors.surface
    border.width: active ? 2 : 1
    border.color: active ? Theme.colors.primary : Theme.colors.border

    readonly property string standing: showSets
        ? qsTr("Sets %1 · Legs %2").arg(setsWon).arg(legsWon)
        : qsTr("Legs %1").arg(legsWon)
    readonly property string shownScore: scoreText !== "" ? scoreText : String(score)

    opacity: out ? 0.45 : 1

    // Wide: name + standing on the left, score on the right.
    RowLayout {
        visible: !root.compact
        anchors.fill: parent
        anchors.leftMargin: Theme.padding
        anchors.rightMargin: Theme.padding
        spacing: Theme.spacing

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Label {
                Layout.fillWidth: true
                text: root.name
                color: Theme.colors.text
                font.pixelSize: Theme.fonts.sizeMedium
                font.bold: root.active
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                text: root.detail !== "" ? root.detail + " · " + root.standing : root.standing
                color: Theme.colors.textMuted
                font.pixelSize: Theme.fonts.sizeSmall
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                visible: root.showAverages
                text: qsTr("Avg  Leg %1 · Match %2").arg(root.legAverageText).arg(root.matchAverageText)
                color: Theme.colors.text
                font.pixelSize: Theme.fonts.sizeSmall
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
            }
        }
        Label {
            text: root.shownScore
            color: Theme.colors.text
            font.pixelSize: Theme.fonts.sizeXLarge
            font.bold: true
            font.features: { "tnum": 1 }
        }
    }

    // Compact: stacked and centered.
    ColumnLayout {
        visible: root.compact
        anchors.fill: parent
        anchors.margins: 6
        spacing: 0
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: root.name
            color: Theme.colors.text
            font.pixelSize: Theme.fonts.sizeSmall
            font.bold: root.active
            elide: Text.ElideRight
        }
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: root.shownScore
            color: Theme.colors.text
            font.pixelSize: Theme.fonts.sizeLarge
            font.bold: true
            font.features: { "tnum": 1 }
        }
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: root.detail !== "" ? root.detail
                : root.showSets ? qsTr("S%1 · L%2").arg(root.setsWon).arg(root.legsWon) : qsTr("L%1").arg(root.legsWon)
            elide: Text.ElideRight
            color: Theme.colors.textMuted
            font.pixelSize: 11
        }
        Label {
            Layout.fillWidth: true
            visible: root.showAverages
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("Ø %1 · %2").arg(root.legAverageText).arg(root.matchAverageText)
            elide: Text.ElideRight
            color: Theme.colors.text
            font.pixelSize: 11
            font.features: { "tnum": 1 }
        }
    }
}
