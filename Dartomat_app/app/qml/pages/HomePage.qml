import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

Page {
    id: root

    signal newGameClicked()
    signal resumeGameClicked()
    signal statisticsClicked()
    signal tournamentsClicked()
    signal settingsClicked()

    readonly property bool wide: width >= Theme.wideBreakpoint
    // A match exists that isn't finished and saved yet.
    readonly property bool hasRunningGame: GameController.state !== GameController.GameState.NotStarted
        && (GameController.state !== GameController.GameState.MatchFinished || GameController.awaitingConfirmation)

    background: Rectangle {
        color: Theme.colors.background
    }

    ConnectionIndicator {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: Theme.spacing
        z: 1
        onClicked: root.settingsClicked()
    }

    GridLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 2 * Theme.padding, root.wide ? 820 : 420)
        columns: root.wide ? 2 : 1
        columnSpacing: 48
        rowSpacing: Theme.padding * 2

        Dartboard {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: root.wide ? 340 : Math.min(240, root.height * 0.32)
            Layout.preferredHeight: Layout.preferredWidth
            interactive: false
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing * 1.5

            Label {
                Layout.fillWidth: true
                text: qsTr("Dartomat")
                color: Theme.colors.text
                font.pixelSize: 40
                font.bold: true
                horizontalAlignment: root.wide ? Text.AlignLeft : Text.AlignHCenter
            }
            Label {
                Layout.fillWidth: true
                Layout.bottomMargin: Theme.spacing
                text: qsTr("Home of Darts")
                color: Theme.colors.textMuted
                horizontalAlignment: root.wide ? Text.AlignLeft : Text.AlignHCenter
            }

            AppButton {
                Layout.fillWidth: true
                visible: root.hasRunningGame
                kind: AppButton.Primary
                text: qsTr("Resume game")
                onClicked: root.resumeGameClicked()
            }
            AppButton {
                Layout.fillWidth: true
                kind: root.hasRunningGame ? AppButton.Secondary : AppButton.Primary
                text: qsTr("New game")
                onClicked: root.newGameClicked()
            }
            AppButton {
                Layout.fillWidth: true
                text: qsTr("Tournaments")
                onClicked: root.tournamentsClicked()
            }
            AppButton {
                Layout.fillWidth: true
                text: qsTr("Statistics")
                onClicked: root.statisticsClicked()
            }
            AppButton {
                Layout.fillWidth: true
                text: qsTr("Settings")
                onClicked: root.settingsClicked()
            }
        }
    }
}
