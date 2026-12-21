import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// The darts of the current turn, large enough to be read from the oche:
// three tiles with the field and its points, then the turn total.
Item {
    id: root

    // [{ sector, ring, points }] -- at most 3
    property var darts: []
    property bool compact: false
    // The turn is over (3 darts or bust) and waits for "Next".
    property bool turnComplete: false
    property bool bust: false

    readonly property int turnTotal: {
        let total = 0
        for (const dart of darts)
            total += dart.points
        return total
    }
    readonly property real labelSize: Math.max(22, Math.min(height * 0.42, 72))

    implicitHeight: compact ? 72 : 150

    RowLayout {
        anchors.fill: parent
        spacing: root.compact ? 6 : Theme.spacing

        Repeater {
            model: 3
            Rectangle {
                id: tile
                required property int index
                readonly property var dart: index < root.darts.length ? root.darts[index] : null
                // The tile the next dart goes into.
                readonly property bool next: !root.turnComplete && index === root.darts.length

                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                radius: Theme.radius
                color: dart ? Theme.colors.surfaceAlt : Theme.colors.surface
                border.width: next ? 2 : 1
                border.color: next ? Theme.colors.primary : Theme.colors.border

                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 0
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: tile.dart ? Theme.dartLabel(tile.dart.sector, tile.dart.ring) : ""
                        color: Theme.colors.text
                        font.pixelSize: root.labelSize
                        font.bold: true
                    }
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        visible: tile.dart !== null && !root.compact
                        text: tile.dart ? tile.dart.points : ""
                        color: Theme.colors.textMuted
                        font.pixelSize: Theme.fonts.sizeMedium
                        font.features: { "tnum": 1 }
                    }
                }
            }
        }

        // Turn total, and what happens next.
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 1
            radius: Theme.radius
            color: root.bust ? Qt.darker(Theme.colors.warning, 1.6) : Theme.colors.surface
            border.width: root.turnComplete ? 2 : 1
            border.color: root.bust ? Theme.colors.warning
                : root.turnComplete ? Theme.colors.primary : Theme.colors.border

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 0
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: root.bust ? qsTr("BUST") : root.turnTotal
                    color: root.bust ? "#ffffff" : Theme.colors.text
                    font.pixelSize: root.labelSize
                    font.bold: true
                    font.features: { "tnum": 1 }
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: root.turnComplete ? qsTr("press Next") : qsTr("Turn")
                    color: root.bust ? "#ffffff" : root.turnComplete ? Theme.colors.text : Theme.colors.textMuted
                    font.pixelSize: root.compact ? Theme.fonts.sizeSmall : Theme.fonts.sizeMedium
                    font.bold: root.turnComplete
                }
            }
        }
    }
}
