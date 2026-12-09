import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// Per-player statistics and the history of saved matches.
Page {
    id: root

    signal backClicked()

    background: Rectangle {
        color: Theme.colors.background
    }

    header: PageHeader {
        title: qsTr("Statistics")
        onBackClicked: root.backClicked()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Segmented tabs, same look as the board/keypad switch in a game.
        RowLayout {
            id: tabs
            property int currentIndex: 0
            Layout.fillWidth: true
            Layout.maximumWidth: 720
            Layout.alignment: Qt.AlignHCenter
            Layout.margins: Theme.padding
            Layout.bottomMargin: 0
            spacing: 6
            Repeater {
                model: [qsTr("Players"), qsTr("History")]
                AppButton {
                    required property int index
                    required property string modelData
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    text: modelData
                    checkable: true
                    checked: tabs.currentIndex === index
                    onClicked: tabs.currentIndex = index
                }
            }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: tabs.currentIndex

            // --- Players --------------------------------------------------
            // Centered column, at most 720 px wide.
            Item {
            ListView {
                id: playerStats
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(parent.width - 2 * Theme.padding, 720)
                height: parent.height
                clip: true
                spacing: Theme.spacing
                topMargin: Theme.padding
                bottomMargin: Theme.padding
                model: PlayerController.players
                ScrollBar.vertical: ScrollBar {}

                Label {
                    anchors.centerIn: parent
                    visible: playerStats.count === 0
                    text: qsTr("No players yet.")
                    color: Theme.colors.textMuted
                }

                delegate: SectionCard {
                    id: statsCard
                    required property var modelData
                    // Re-query whenever a match was saved (gameHistory and
                    // dataChanged share the same notify signal).
                    readonly property var stats: {
                        StatisticsController.gameHistory
                        return StatisticsController.playerStatistics(modelData.id)
                    }

                    width: playerStats.width
                    title: modelData.name

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 3
                        columnSpacing: Theme.padding

                        Repeater {
                            model: [
                                { label: qsTr("3-dart average"), value: statsCard.stats.threeDartAverage.toFixed(1) },
                                { label: statsCard.stats.checkoutAttempts > 0
                                      ? qsTr("Checkout %1/%2").arg(statsCard.stats.successfulCheckouts).arg(statsCard.stats.checkoutAttempts)
                                      : qsTr("Checkout"),
                                  value: statsCard.stats.checkoutAttempts > 0
                                      ? qsTr("%1%").arg(statsCard.stats.checkoutPercentage.toFixed(1))
                                      : "–" },
                                { label: qsTr("Darts thrown"), value: String(statsCard.stats.totalThrows) }
                            ]
                            ColumnLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                spacing: 2
                                Label {
                                    Layout.fillWidth: true
                                    text: parent.modelData.value
                                    elide: Text.ElideRight
                                    color: Theme.colors.text
                                    font.pixelSize: Theme.fonts.sizeLarge
                                    font.bold: true
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: parent.modelData.label
                                    color: Theme.colors.textMuted
                                    font.pixelSize: Theme.fonts.sizeSmall
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }
                }
            }
            }

            // --- History --------------------------------------------------
            // Centered column, at most 720 px wide.
            Item {
            ListView {
                id: history
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(parent.width - 2 * Theme.padding, 720)
                height: parent.height
                clip: true
                spacing: Theme.spacing
                topMargin: Theme.padding
                bottomMargin: Theme.padding
                model: StatisticsController.gameHistory
                ScrollBar.vertical: ScrollBar {}

                Label {
                    anchors.centerIn: parent
                    visible: history.count === 0
                    text: qsTr("No saved games yet.")
                    color: Theme.colors.textMuted
                }

                delegate: SectionCard {
                    id: gameCard
                    required property var modelData

                    width: history.width
                    title: new Date(modelData.playedAt).toLocaleString(Qt.locale(), Locale.ShortFormat)

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("%1 · %2 · First to %3 legs%4")
                            .arg(gameCard.modelData.startingScore)
                            .arg(Theme.checkoutRuleName(gameCard.modelData.checkoutRule))
                            .arg(gameCard.modelData.legsToWinSet)
                            .arg(gameCard.modelData.setsToWinMatch > 1 ? qsTr(", %1 sets").arg(gameCard.modelData.setsToWinMatch) : "")
                        color: Theme.colors.textMuted
                        font.pixelSize: Theme.fonts.sizeSmall
                        elide: Text.ElideRight
                    }

                    Repeater {
                        model: gameCard.modelData.players
                        RowLayout {
                            required property var modelData
                            readonly property bool isWinner: modelData.id === gameCard.modelData.winnerPlayerId
                            Layout.fillWidth: true
                            Label {
                                Layout.fillWidth: true
                                text: parent.modelData.name.length > 0 ? parent.modelData.name : qsTr("(deleted player)")
                                color: parent.isWinner ? Theme.colors.success : Theme.colors.text
                                font.bold: parent.isWinner
                                elide: Text.ElideRight
                            }
                            Label {
                                visible: parent.isWinner
                                text: qsTr("Winner")
                                color: Theme.colors.success
                                font.pixelSize: Theme.fonts.sizeSmall
                                font.bold: true
                            }
                            Label {
                                visible: gameCard.modelData.setsToWinMatch > 1
                                text: qsTr("%1 sets").arg(parent.modelData.setsWon)
                                color: Theme.colors.textMuted
                            }
                        }
                    }
                }
            }
            }
        }
    }
}
