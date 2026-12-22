import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// The cricket scoreboard: one column per player, one row per number
// (20 at the top, bull at the bottom) with the marks as / X and a circled
// X once closed. Numbers everyone has closed are dimmed.
Rectangle {
    id: root

    // GameController.players, cricketMarks and cricketDeadTargets
    property var players: []
    property var marks: []
    property var deadTargets: []
    property bool showPoints: true
    property bool compact: false

    // Target indexes as GameController counts them (0 = 15 ... 5 = 20, 6 = bull),
    // in the order shown.
    readonly property var order: [5, 4, 3, 2, 1, 0, 6]
    readonly property var labels: ["15", "16", "17", "18", "19", "20", qsTr("Bull")]
    readonly property int labelWidth: compact ? 34 : 52
    readonly property int markSize: compact ? Theme.fonts.sizeMedium : Theme.fonts.sizeLarge

    function marksOf(playerIndex, target) {
        if (playerIndex >= marks.length)
            return 0
        return marks[playerIndex].marks[target]
    }

    implicitHeight: column.implicitHeight + 2 * Theme.spacing
    radius: Theme.radius
    color: Theme.colors.surface
    border.color: Theme.colors.border
    border.width: 1

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: Theme.spacing
        spacing: root.compact ? 0 : 2

        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Item { Layout.preferredWidth: root.labelWidth }
            Repeater {
                model: root.players
                Label {
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.name
                    elide: Text.ElideRight
                    color: modelData.isCurrent ? Theme.colors.primary : Theme.colors.text
                    font.bold: modelData.isCurrent
                    font.pixelSize: root.compact ? Theme.fonts.sizeSmall : Theme.fonts.sizeMedium
                }
            }
        }

        Repeater {
            model: root.order
            RowLayout {
                id: targetRow
                required property int modelData
                readonly property bool dead: root.deadTargets.length > modelData && root.deadTargets[modelData]

                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: root.compact ? 20 : 30
                spacing: 4
                opacity: dead ? 0.35 : 1

                Label {
                    Layout.preferredWidth: root.labelWidth
                    text: root.labels[targetRow.modelData]
                    color: Theme.colors.textMuted
                    font.bold: true
                    font.pixelSize: root.compact ? Theme.fonts.sizeSmall : Theme.fonts.sizeMedium
                }
                Repeater {
                    model: root.players.length
                    Item {
                        id: cell
                        required property int index
                        readonly property int count: root.marksOf(index, targetRow.modelData)

                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredWidth: 1

                        Rectangle {
                            anchors.centerIn: parent
                            visible: cell.count >= 3
                            width: Math.min(parent.width, parent.height) * 0.9
                            height: width
                            radius: width / 2
                            color: "transparent"
                            border.width: 2
                            border.color: Theme.colors.success
                        }
                        Label {
                            anchors.centerIn: parent
                            text: cell.count === 1 ? "/" : cell.count >= 2 ? "X" : ""
                            color: cell.count >= 3 ? Theme.colors.success : Theme.colors.text
                            font.pixelSize: root.markSize
                            font.bold: true
                        }
                    }
                }
            }
        }

        RowLayout {
            visible: root.showPoints
            Layout.fillWidth: true
            Layout.topMargin: 2
            spacing: 4
            Label {
                Layout.preferredWidth: root.labelWidth
                text: qsTr("Pts")
                color: Theme.colors.textMuted
                font.pixelSize: Theme.fonts.sizeSmall
            }
            Repeater {
                model: root.players
                Label {
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.score
                    color: Theme.colors.text
                    font.bold: true
                    font.pixelSize: root.compact ? Theme.fonts.sizeMedium : Theme.fonts.sizeLarge
                    font.features: { "tnum": 1 }
                }
            }
        }
    }
}
