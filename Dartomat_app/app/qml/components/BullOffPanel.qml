import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// The bull-off before a match: who throws at the bull now, and every
// player's dart so far. "Starts" next to a name ends it by hand (e.g. when
// darts entered on the keypad can't be told apart).
Rectangle {
    id: root

    // GameController.bullOffPlayers
    property var players: []
    property int round: 1
    property bool compact: false

    readonly property var thrower: {
        for (const player of players) {
            if (player.throwing)
                return player
        }
        return null
    }

    // Within the bull rings and for misses the distance doesn't count.
    function decidesByDistance(ring) {
        return ring === GameController.Ring.Single || ring === GameController.Ring.Double
            || ring === GameController.Ring.Treble
    }

    implicitHeight: layout.implicitHeight + 2 * (compact ? Theme.spacing : Theme.padding)
    radius: Theme.radius
    color: Theme.colors.surface
    border.color: Theme.colors.border
    border.width: 1

    ColumnLayout {
        id: layout
        anchors.fill: parent
        anchors.margins: root.compact ? Theme.spacing : Theme.padding
        spacing: root.compact ? 4 : Theme.spacing

        Label {
            Layout.fillWidth: true
            text: root.round > 1 ? qsTr("Bull-off · tie, throw again") : qsTr("Bull-off · closest to the bull starts")
            color: root.round > 1 ? Theme.colors.warning : Theme.colors.textMuted
            font.pixelSize: Theme.fonts.sizeSmall
            font.bold: root.round > 1
            elide: Text.ElideRight
            horizontalAlignment: root.compact ? Text.AlignLeft : Text.AlignHCenter
        }
        Label {
            Layout.fillWidth: true
            text: root.thrower ? qsTr("%1 to throw").arg(root.thrower.name) : ""
            color: Theme.colors.text
            font.pixelSize: root.compact ? Theme.fonts.sizeLarge : Theme.fonts.sizeXLarge
            font.bold: true
            elide: Text.ElideRight
            horizontalAlignment: root.compact ? Text.AlignLeft : Text.AlignHCenter
        }

        Repeater {
            model: root.players
            RowLayout {
                id: row
                required property int index
                required property var modelData
                Layout.fillWidth: true
                spacing: Theme.spacing
                // Out of a later round: shown faded.
                opacity: modelData.competing || root.round === 1 ? 1 : 0.45

                Rectangle {
                    implicitWidth: 6
                    implicitHeight: 6
                    radius: 3
                    color: row.modelData.throwing ? Theme.colors.primary : "transparent"
                }
                Label {
                    Layout.fillWidth: true
                    text: row.modelData.name
                    color: Theme.colors.text
                    font.bold: row.modelData.throwing
                    elide: Text.ElideRight
                }
                Label {
                    text: !row.modelData.thrown ? "–"
                        : Theme.dartLabel(row.modelData.sector, row.modelData.ring)
                          + (row.modelData.distance >= 0 && root.decidesByDistance(row.modelData.ring)
                             ? qsTr("  %1 mm").arg(row.modelData.distance.toFixed(0)) : "")
                    color: Theme.colors.text
                    font.bold: true
                    font.features: { "tnum": 1 }
                }
                AppButton {
                    kind: AppButton.Flat
                    text: qsTr("Starts")
                    font.pixelSize: Theme.fonts.sizeSmall
                    onClicked: GameController.decideBullOff(row.index)
                }
            }
        }
    }
}
