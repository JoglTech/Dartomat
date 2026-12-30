import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// Per-player statistics and the history of saved matches.
Page {
    id: root

    signal backClicked()

    // A grid of figures: big value above a small label.
    component StatGrid: GridLayout {
        property var values: []
        Layout.fillWidth: true
        columnSpacing: Theme.padding
        rowSpacing: Theme.spacing

        Repeater {
            model: parent.values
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

                // The board's accuracy, over all saved games.
                header: Item {
                    width: playerStats.width
                    height: boardCard.implicitHeight + Theme.spacing
                    SectionCard {
                        id: boardCard
                        readonly property var accuracy: {
                            StatisticsController.gameHistory
                            return StatisticsController.boardAccuracy()
                        }
                        width: parent.width
                        title: qsTr("Board")

                        StatGrid {
                            visible: boardCard.accuracy.total > 0
                            columns: playerStats.width >= 520 ? 4 : 2
                            values: [
                                { label: qsTr("Recognized correctly"),
                                  value: qsTr("%1%").arg(boardCard.accuracy.percent.toFixed(1)) },
                                { label: qsTr("Darts counted"), value: String(boardCard.accuracy.total) },
                                { label: qsTr("Corrected by hand"), value: String(boardCard.accuracy.corrected) }
                            ]
                        }
                        Label {
                            Layout.fillWidth: true
                            visible: boardCard.accuracy.total === 0
                            text: qsTr("No games with a board yet.")
                            color: Theme.colors.textMuted
                        }
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("A dart counts as wrong if it was changed, or entered by hand while the board was connected.")
                            color: Theme.colors.textMuted
                            font.pixelSize: Theme.fonts.sizeSmall
                            wrapMode: Text.WordWrap
                        }
                    }
                }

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
                    readonly property var perGame: {
                        StatisticsController.gameHistory
                        return StatisticsController.gameTypeStatistics(modelData.id)
                    }
                    readonly property int columns: playerStats.width >= 520 ? 4 : 2
                    readonly property int dartsThrown: {
                        let sum = 0
                        for (const game of perGame)
                            sum += game.dartsThrown
                        return sum
                    }
                    readonly property string mostPlayed: {
                        let most = null
                        for (const game of perGame) {
                            if (!most || game.gamesPlayed > most.gamesPlayed)
                                most = game
                        }
                        return most ? Theme.gameTypeName(most.gameType) : "\u2013"
                    }

                    width: playerStats.width
                    title: modelData.name

                    StatGrid {
                        columns: statsCard.columns
                        values: [
                            { label: qsTr("Games won"),
                              value: qsTr("%1/%2").arg(statsCard.stats.gamesWon).arg(statsCard.stats.gamesPlayed) },
                            { label: qsTr("Win rate"),
                              value: statsCard.stats.gamesPlayed > 0
                                  ? qsTr("%1%").arg((100 * statsCard.stats.gamesWon / statsCard.stats.gamesPlayed).toFixed(0))
                                  : "\u2013" },
                            { label: qsTr("Darts thrown"), value: String(statsCard.dartsThrown) },
                            { label: qsTr("Most played"), value: statsCard.mostPlayed }
                        ]
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: statsCard.perGame.length === 0
                        text: qsTr("No games played yet.")
                        color: Theme.colors.textMuted
                    }

                    // One block per game type the player has played.
                    Repeater {
                        model: statsCard.perGame
                        ColumnLayout {
                            id: gameBlock
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.topMargin: Theme.spacing
                            spacing: Theme.spacing

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: 1
                                color: Theme.colors.border
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    Layout.fillWidth: true
                                    text: Theme.gameTypeName(gameBlock.modelData.gameType)
                                    color: Theme.colors.text
                                    font.bold: true
                                    elide: Text.ElideRight
                                }
                                Label {
                                    text: qsTr("%1/%2 won · %3 darts").arg(gameBlock.modelData.gamesWon)
                                        .arg(gameBlock.modelData.gamesPlayed).arg(gameBlock.modelData.dartsThrown)
                                    color: Theme.colors.textMuted
                                    font.pixelSize: Theme.fonts.sizeSmall
                                }
                            }
                            StatGrid {
                                columns: statsCard.columns
                                values: gameBlock.modelData.values
                            }
                            // Side by side when there is room.
                            GridLayout {
                                Layout.fillWidth: true
                                columns: statsCard.columns >= 4 ? 2 : 1
                                columnSpacing: Theme.padding * 2
                                rowSpacing: Theme.spacing
                                TrendChart {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    values: gameBlock.modelData.trend
                                    label: gameBlock.modelData.trendLabel
                                    percent: gameBlock.modelData.trendPercent
                                }
                                HitsChart {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    counts: gameBlock.modelData.hits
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
                        text: Theme.gameDescription(gameCard.modelData.gameType, gameCard.modelData)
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
