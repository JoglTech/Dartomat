import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// Number-pad dart entry: pick Double/Treble first (optional), then the
// number. The modifier resets after every dart.
Item {
    id: root

    property bool interactive: true
    signal hit(int sector, int ring)

    property int modifier: GameController.Ring.Single

    implicitWidth: 360
    implicitHeight: 320

    function enter(sector) {
        root.hit(sector, root.modifier)
        root.modifier = GameController.Ring.Single
    }

    readonly property string prefix: modifier === GameController.Ring.Double ? "D"
                                   : modifier === GameController.Ring.Treble ? "T" : ""

    ColumnLayout {
        anchors.fill: parent
        spacing: 6
        enabled: root.interactive

        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            AppButton {
                Layout.fillWidth: true
                text: qsTr("Double")
                checkable: true
                checked: root.modifier === GameController.Ring.Double
                onClicked: root.modifier = checked ? GameController.Ring.Double : GameController.Ring.Single
            }
            AppButton {
                Layout.fillWidth: true
                text: qsTr("Treble")
                checkable: true
                checked: root.modifier === GameController.Ring.Treble
                onClicked: root.modifier = checked ? GameController.Ring.Treble : GameController.Ring.Single
            }
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: 5
            rowSpacing: 6
            columnSpacing: 6

            Repeater {
                model: 20
                AppButton {
                    required property int index
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1 // equal column widths
                    text: root.prefix + (index + 1)
                    font.bold: true
                    onClicked: root.enter(index + 1)
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            AppButton {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                text: "25"
                enabled: root.modifier === GameController.Ring.Single
                onClicked: root.hit(25, GameController.Ring.OuterBull)
            }
            AppButton {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                text: qsTr("Bull")
                enabled: root.modifier !== GameController.Ring.Treble
                onClicked: {
                    root.hit(25, GameController.Ring.InnerBull)
                    root.modifier = GameController.Ring.Single
                }
            }
            AppButton {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                text: qsTr("Miss")
                onClicked: {
                    root.hit(0, GameController.Ring.Miss)
                    root.modifier = GameController.Ring.Single
                }
            }
        }
    }
}
