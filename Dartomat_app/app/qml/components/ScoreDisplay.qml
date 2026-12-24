import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// The player to throw: remaining score (large), the darts of this turn in
// three slots, and the turn total. The darts can be left to a TurnDarts.
Rectangle {
    id: root

    property string playerName
    property int score
    // How the game shows the score ("Bull", "3/7"...); empty = the number.
    property string scoreText
    // A note on the player ("Not in yet") and what to aim at ("D17").
    property string detail
    property string target
    // [{ sector, ring, points }] -- at most 3
    property var darts: []
    property bool compact: false
    property bool showDarts: true
    // 3-dart averages of this leg and the match (X01); negative: none.
    property real legAverage: -1
    property real matchAverage: -1
    property int legDarts: 0
    property int matchDarts: 0
    // The turn is over (3 darts or bust) and waits for "Next".
    property bool turnComplete: false
    property bool bust: false

    readonly property int turnTotal: {
        let total = 0
        for (const dart of darts)
            total += dart.points
        return total
    }

    implicitWidth: 320
    implicitHeight: layout.implicitHeight + 2 * (compact ? Theme.spacing : Theme.padding)
    radius: Theme.radius
    color: Theme.colors.surface
    border.color: Theme.colors.border
    border.width: 1

    GridLayout {
        id: layout
        anchors.fill: parent
        anchors.margins: root.compact ? Theme.spacing : Theme.padding
        columns: root.compact && root.showDarts ? 2 : 1
        columnSpacing: Theme.padding
        rowSpacing: root.compact ? 2 : Theme.spacing

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Label {
                Layout.fillWidth: true
                text: qsTr("%1 to throw").arg(root.playerName)
                color: Theme.colors.textMuted
                font.pixelSize: root.compact ? Theme.fonts.sizeSmall : Theme.fonts.sizeLarge
                elide: Text.ElideRight
                horizontalAlignment: root.compact ? Text.AlignLeft : Text.AlignHCenter
            }
            Label {
                Layout.fillWidth: true
                text: root.scoreText !== "" ? root.scoreText : root.score
                color: Theme.colors.text
                font.pixelSize: root.compact ? 44 : 84
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 20
                font.bold: true
                font.features: { "tnum": 1 }
                horizontalAlignment: root.compact ? Text.AlignLeft : Text.AlignHCenter
            }
            Label {
                Layout.fillWidth: true
                visible: text !== ""
                // The target only if the score doesn't already say it (Around the Clock).
                text: [root.target !== "" && root.target !== root.scoreText ? qsTr("Target: %1").arg(root.target) : "",
                       root.detail]
                    .filter((part) => part !== "").join(" · ")
                color: Theme.colors.primary
                font.pixelSize: root.compact ? Theme.fonts.sizeSmall : Theme.fonts.sizeMedium
                font.bold: true
                elide: Text.ElideRight
                horizontalAlignment: root.compact ? Text.AlignLeft : Text.AlignHCenter
            }
            Label {
                Layout.fillWidth: true
                visible: root.legAverage >= 0
                text: qsTr("Average  Leg %1 · Match %2").arg(Theme.averageText(root.legAverage, root.legDarts))
                    .arg(Theme.averageText(root.matchAverage, root.matchDarts))
                color: Theme.colors.textMuted
                font.pixelSize: root.compact ? Theme.fonts.sizeSmall : Theme.fonts.sizeMedium
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
                horizontalAlignment: root.compact ? Text.AlignLeft : Text.AlignHCenter
            }
        }

        ColumnLayout {
            visible: root.showDarts
            Layout.fillWidth: !root.compact
            Layout.alignment: root.compact ? Qt.AlignRight | Qt.AlignVCenter : Qt.AlignHCenter
            spacing: 4

            Row {
                Layout.alignment: Qt.AlignHCenter
                spacing: 6
                Repeater {
                    model: 3
                    Rectangle {
                        required property int index
                        readonly property var dart: index < root.darts.length ? root.darts[index] : null
                        width: root.compact ? 46 : 64
                        height: root.compact ? 32 : 40
                        radius: 6
                        color: dart ? Theme.colors.surfaceAlt : "transparent"
                        border.width: 1
                        border.color: Theme.colors.border
                        Label {
                            anchors.centerIn: parent
                            text: parent.dart ? Theme.dartLabel(parent.dart.sector, parent.dart.ring) : ""
                            color: Theme.colors.text
                            font.pixelSize: root.compact ? Theme.fonts.sizeSmall : Theme.fonts.sizeMedium
                            font.bold: true
                        }
                    }
                }
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                text: root.bust ? qsTr("BUST · press Next")
                    : root.turnComplete ? qsTr("Turn: %1 · press Next").arg(root.turnTotal)
                    : qsTr("Turn: %1").arg(root.turnTotal)
                color: root.bust ? Theme.colors.warning : root.turnComplete ? Theme.colors.text : Theme.colors.textMuted
                font.pixelSize: Theme.fonts.sizeSmall
                font.bold: root.turnComplete
            }
        }
    }
}
