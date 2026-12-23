import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// All local tournaments (running first in the list as they are newest),
// the hall of fame, and the way to a new one.
Page {
    id: root

    signal backClicked()
    signal newTournamentClicked()
    signal tournamentOpened()

    readonly property bool wide: width >= Theme.wideBreakpoint
    readonly property var tournaments: TournamentController.tournaments

    background: Rectangle {
        color: Theme.colors.background
    }

    header: PageHeader {
        title: qsTr("Tournaments")
        onBackClicked: root.backClicked()
    }

    footer: Rectangle {
        implicitHeight: newButton.implicitHeight + 2 * Theme.spacing
        color: Theme.colors.surface
        AppButton {
            id: newButton
            anchors.fill: parent
            anchors.margins: Theme.spacing
            kind: AppButton.Primary
            text: qsTr("New tournament")
            onClicked: root.newTournamentClicked()
        }
    }

    Flickable {
        anchors.fill: parent
        contentHeight: grid.implicitHeight + 2 * Theme.padding
        clip: true
        ScrollBar.vertical: ScrollBar {}

        GridLayout {
            id: grid
            x: Theme.padding
            y: Theme.padding
            width: parent.width - 2 * Theme.padding
            columns: root.wide ? 2 : 1
            columnSpacing: Theme.padding
            rowSpacing: Theme.padding

            SectionCard {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 3
                title: qsTr("Tournaments")

                Label {
                    visible: root.tournaments.length === 0
                    Layout.fillWidth: true
                    text: qsTr("No tournaments yet. Start one: knockout, league, or groups followed by a knockout. Every match is a normal game and counts in the statistics.")
                    color: Theme.colors.textMuted
                    wrapMode: Text.WordWrap
                }

                Repeater {
                    model: root.tournaments

                    Rectangle {
                        id: entry
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: entryRow.implicitHeight + 2 * Theme.spacing
                        radius: Theme.radius
                        color: tap.pressed ? Theme.colors.surfaceAlt : Theme.colors.background
                        border.color: entry.modelData.finished ? Theme.colors.border : Theme.colors.primary
                        border.width: 1

                        TapHandler {
                            id: tap
                            onTapped: {
                                if (TournamentController.openTournament(entry.modelData.id))
                                    root.tournamentOpened()
                            }
                        }

                        RowLayout {
                            id: entryRow
                            anchors.fill: parent
                            anchors.margins: Theme.spacing
                            anchors.leftMargin: Theme.padding
                            spacing: Theme.spacing

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label {
                                    Layout.fillWidth: true
                                    text: entry.modelData.name
                                    color: Theme.colors.text
                                    font.bold: true
                                    elide: Text.ElideRight
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("%1 · %2 · %3 players · %4")
                                        .arg(entry.modelData.formatName)
                                        .arg(Theme.gameTypeName(entry.modelData.gameType))
                                        .arg(entry.modelData.playerCount)
                                        .arg(entry.modelData.createdAt)
                                    color: Theme.colors.textMuted
                                    font.pixelSize: Theme.fonts.sizeSmall
                                    elide: Text.ElideRight
                                }
                            }
                            Label {
                                text: entry.modelData.finished
                                    ? "★ " + entry.modelData.winnerName
                                    : qsTr("%1 / %2").arg(entry.modelData.played).arg(entry.modelData.total)
                                color: entry.modelData.finished ? Theme.colors.success : Theme.colors.primary
                                font.bold: true
                            }
                            AppButton {
                                kind: AppButton.Flat
                                text: "✕"
                                textColor: Theme.colors.danger
                                Accessible.name: qsTr("Delete tournament")
                                onClicked: deleteDialog.openFor(entry.modelData.id, entry.modelData.name)
                            }
                        }
                    }
                }
            }

            SectionCard {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 2
                title: qsTr("Hall of fame")

                Label {
                    visible: TournamentController.hallOfFame.length === 0
                    Layout.fillWidth: true
                    text: qsTr("Tournament winners are listed here.")
                    color: Theme.colors.textMuted
                    wrapMode: Text.WordWrap
                }
                Repeater {
                    model: TournamentController.hallOfFame
                    RowLayout {
                        required property int index
                        required property var modelData
                        Layout.fillWidth: true
                        Label {
                            text: String(index + 1) + "."
                            color: index === 0 ? Theme.colors.success : Theme.colors.textMuted
                            font.bold: index === 0
                            Layout.preferredWidth: 28
                        }
                        Label {
                            Layout.fillWidth: true
                            text: modelData.name
                            color: Theme.colors.text
                            elide: Text.ElideRight
                        }
                        Label {
                            text: modelData.titles === 1 ? qsTr("1 title") : qsTr("%1 titles").arg(modelData.titles)
                            color: Theme.colors.success
                            font.bold: true
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: deleteDialog

        property int tournamentId: -1
        property string tournamentName

        function openFor(id, name) {
            tournamentId = id
            tournamentName = name
            open()
        }

        anchors.centerIn: Overlay.overlay
        width: Math.min(root.width - 2 * Theme.padding, 380)
        modal: true
        title: qsTr("Delete %1?").arg(tournamentName)
        standardButtons: Dialog.Yes | Dialog.Cancel

        Label {
            width: parent.width
            text: qsTr("The tournament is removed. Its games stay in the history and statistics.")
            color: Theme.colors.text
            wrapMode: Text.WordWrap
        }

        onAccepted: TournamentController.removeTournament(tournamentId)
    }
}
