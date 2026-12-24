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
    // Which mode the menu shows. Online is a placeholder for now.
    property bool online: false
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

            // --- Mode ---------------------------------------------------
            RowLayout {
                Layout.fillWidth: true
                Layout.bottomMargin: Theme.spacing
                spacing: 6
                Repeater {
                    model: [{ text: qsTr("Offline"), online: false }, { text: qsTr("Online"), online: true }]
                    AppButton {
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        text: modelData.text
                        checkable: true
                        checked: root.online === modelData.online
                        kind: checked ? AppButton.Primary : AppButton.Secondary
                        onClicked: root.online = modelData.online
                    }
                }
            }

            // --- Online (not there yet) ---------------------------------
            Label {
                visible: root.online
                Layout.fillWidth: true
                text: qsTr("Online mode is coming soon: matches against friends anywhere, player cards, levels, achievements and seasons.")
                color: Theme.colors.textMuted
                wrapMode: Text.WordWrap
                horizontalAlignment: root.wide ? Text.AlignLeft : Text.AlignHCenter
            }
            AppButton {
                visible: root.online
                Layout.fillWidth: true
                kind: AppButton.Primary
                text: qsTr("Play online")
                onClicked: onlineHint.visible = true
            }
            AppButton {
                visible: root.online
                Layout.fillWidth: true
                text: qsTr("Sign in")
                onClicked: onlineHint.visible = true
            }
            Label {
                id: onlineHint
                visible: false
                Layout.fillWidth: true
                text: qsTr("Not available yet.")
                color: Theme.colors.warning
                horizontalAlignment: root.wide ? Text.AlignLeft : Text.AlignHCenter
                Connections {
                    target: root
                    function onOnlineChanged() { onlineHint.visible = false }
                }
            }

            // --- Offline ------------------------------------------------
            AppButton {
                Layout.fillWidth: true
                visible: root.hasRunningGame && !root.online
                kind: AppButton.Primary
                text: qsTr("Resume game")
                onClicked: root.resumeGameClicked()
            }
            AppButton {
                Layout.fillWidth: true
                visible: !root.online
                kind: root.hasRunningGame ? AppButton.Secondary : AppButton.Primary
                text: qsTr("New game")
                onClicked: root.newGameClicked()
            }
            AppButton {
                Layout.fillWidth: true
                visible: !root.online
                text: qsTr("Tournaments")
                onClicked: root.tournamentsClicked()
            }
            AppButton {
                Layout.fillWidth: true
                visible: !root.online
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
