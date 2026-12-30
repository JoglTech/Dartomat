import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// The running match. Wide screens show the scoreboard and the dart input
// side by side; phones stack them, with a compact horizontal player strip.
// Hits arrive either from the board (wired in C++) or from the manual
// input here; both end up in GameController.recordHit().
Page {
    id: root

    signal backClicked()
    signal settingsClicked()

    readonly property bool wide: width >= Theme.wideBreakpoint
    readonly property int gameState: GameController.state
    readonly property bool inProgress: gameState === GameController.GameState.InProgress
    // Darts can be entered: match running and the current turn still open.
    readonly property bool acceptsDarts: inProgress && !GameController.turnComplete
    readonly property var players: GameController.players
    readonly property var currentPlayer: players.length > 0 ? players[GameController.currentPlayerIndex] : null
    readonly property bool multipleSets: GameController.setsToWinMatch > 1
    readonly property int gameType: GameController.gameType
    readonly property bool isX01: gameType === GameController.GameType.X01
    readonly property bool isCricket: gameType === GameController.GameType.Cricket
    // Games where the points of a turn matter; the others show the target
    // in the turn's summary tile instead.
    readonly property bool showsTurnTotal: gameType === GameController.GameType.X01
        || gameType === GameController.GameType.Highscore || gameType === GameController.GameType.Elimination
    // Cricket counts marks per turn (hits on 15-20 and the bull), not points.
    readonly property int turnMarks: {
        let marks = 0
        for (const dart of GameController.currentTurnDarts) {
            if (dart.ring === GameController.Ring.OuterBull)
                marks += 1
            else if (dart.ring === GameController.Ring.InnerBull)
                marks += 2
            else if (dart.sector >= 15 && dart.ring !== GameController.Ring.Miss)
                marks += dart.ring // Single 1, Double 2, Treble 3
        }
        return marks
    }

    // 0 = dartboard, 1 = keypad
    property int inputMode: 0

    // Manual input goes through the simulated board while it's connected,
    // so it travels the real device path (protocol, reassembly, takeout).
    function enterDart(sector, ring, distanceMm) {
        // The bull-off wants the distance from the centre, which the
        // simulator's protocol path doesn't carry.
        if (GameController.bullOffActive)
            GameController.recordHit(sector, ring, distanceMm === undefined ? -1 : distanceMm)
        else if (DeviceController.simulatorConnected)
            DeviceController.simulateHit(sector, ring)
        else
            GameController.recordHit(sector, ring)
    }

    function playerName(index) {
        return index >= 0 && index < players.length ? players[index].name : ""
    }

    function rematch() {
        GameController.rematch()
    }

    background: Rectangle {
        color: Theme.colors.background
    }

    header: PageHeader {
        title: GameController.bullOffActive ? qsTr("Bull-off") : headerTitle
        readonly property string headerTitle: {
            const leg = root.multipleSets
                ? qsTr("Set %1 · Leg %2").arg(GameController.currentSet).arg(GameController.currentLeg)
                : qsTr("Leg %1").arg(GameController.currentLeg)
            const round = GameController.roundLimit > 0
                ? qsTr("Round %1/%2").arg(Math.min(GameController.round, GameController.roundLimit))
                    .arg(GameController.roundLimit)
                : ""
            return [leg, round].filter((part) => part !== "").join(" · ")
        }
        subtitle: TournamentController.playingMatch && TournamentController.activeMatchTitle !== ""
            ? TournamentController.activeMatchTitle + " · " + Theme.gameDescription(root.gameType, GameController.gameOptions)
            : Theme.gameDescription(root.gameType, GameController.gameOptions)
        onBackClicked: root.backClicked()

        ConnectionIndicator {
            compact: !root.wide
            onClicked: root.settingsClicked()
        }
        // Calibrate the cameras anew, e.g. after one was bumped; also gets the
        // detection out of a state it doesn't find out of alone.
        AppButton {
            visible: DeviceController.canRecalibrate
            kind: AppButton.Flat
            text: root.wide ? qsTr("⟲ Calibrate") : "⟲"
            Accessible.name: qsTr("Calibrate cameras")
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Calibrate the cameras anew")
            onClicked: {
                DeviceController.recalibrateCameras()
                toast.show(qsTr("Calibrating cameras – keep the board clear"), Qt.darker(Theme.colors.textMuted, 1.6))
            }
        }
        AppButton {
            kind: AppButton.Flat
            text: "⋯"
            font.pixelSize: Theme.fonts.sizeLarge
            Accessible.name: qsTr("More")
            onClicked: gameMenu.popup()

            Menu {
                id: gameMenu
                MenuItem {
                    text: qsTr("Board settings")
                    onTriggered: root.settingsClicked()
                }
                MenuItem {
                    text: qsTr("Abandon game")
                    onTriggered: abandonDialog.open()
                }
            }
        }
    }

    GridLayout {
        anchors.fill: parent
        anchors.margins: root.wide ? Theme.padding : Theme.spacing
        columns: root.wide ? 2 : 1
        columnSpacing: Theme.padding
        rowSpacing: Theme.spacing

        // --- Scoreboard ---------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: !root.wide
            Layout.fillHeight: root.wide
            Layout.preferredWidth: root.wide ? Math.min(520, root.width * 0.42) : -1
            spacing: Theme.spacing

            BullOffPanel {
                visible: GameController.bullOffActive
                Layout.fillWidth: true
                compact: !root.wide
                players: GameController.bullOffPlayers
                round: GameController.bullOffRound
            }
            Item {
                visible: GameController.bullOffActive && root.wide
                Layout.fillHeight: true
            }

            ScoreDisplay {
                visible: !GameController.bullOffActive
                Layout.fillWidth: true
                compact: !root.wide
                playerName: root.currentPlayer ? root.currentPlayer.name : ""
                score: root.currentPlayer ? root.currentPlayer.score : 0
                scoreText: root.currentPlayer ? root.currentPlayer.scoreText : ""
                detail: root.currentPlayer ? root.currentPlayer.detail : ""
                target: GameController.targetText
                legAverage: root.currentPlayer ? root.currentPlayer.legAverage : -1
                matchAverage: root.currentPlayer ? root.currentPlayer.matchAverage : -1
                legDarts: root.currentPlayer ? root.currentPlayer.legDarts : 0
                matchDarts: root.currentPlayer ? root.currentPlayer.matchDarts : 0
                showDarts: false
            }

            CricketBoard {
                visible: root.isCricket && !GameController.bullOffActive
                Layout.fillWidth: true
                Layout.fillHeight: root.wide
                Layout.preferredHeight: root.wide ? -1 : implicitHeight
                compact: !root.wide
                players: root.players
                marks: GameController.cricketMarks
                deadTargets: GameController.cricketDeadTargets
                showPoints: GameController.gameOptions.cricketMode !== GameController.CricketMode.NoScore
            }

            ListView {
                id: playerList
                visible: !root.isCricket && !GameController.bullOffActive
                Layout.fillWidth: true
                Layout.fillHeight: root.wide
                Layout.preferredHeight: root.wide ? -1 : (root.isX01 ? 102 : 84)
                orientation: root.wide ? ListView.Vertical : ListView.Horizontal
                spacing: Theme.spacing
                clip: true
                model: root.players
                currentIndex: GameController.currentPlayerIndex
                highlightFollowsCurrentItem: false
                onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)

                delegate: PlayerCard {
                    required property int index
                    required property var modelData
                    width: root.wide ? playerList.width : implicitWidth
                    compact: !root.wide
                    name: modelData.name
                    score: modelData.score
                    scoreText: modelData.scoreText
                    detail: modelData.detail
                    out: modelData.out
                    legAverage: modelData.legAverage
                    matchAverage: modelData.matchAverage
                    legDarts: modelData.legDarts
                    matchDarts: modelData.matchDarts
                    legsWon: modelData.legsWon
                    setsWon: modelData.setsWon
                    showSets: root.multipleSets
                    active: modelData.isCurrent
                }
            }
        }

        // --- Dart input ---------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.spacing

            // The darts of this turn, large: they matter more than the board.
            TurnDarts {
                visible: !GameController.bullOffActive
                Layout.fillWidth: true
                Layout.preferredHeight: root.wide ? Math.max(110, Math.min(root.height * 0.24, 200)) : 72
                compact: !root.wide
                darts: GameController.currentTurnDarts
                bust: GameController.turnBust
                checkout: resultOverlay.legWon
                turnComplete: GameController.turnComplete
                note: GameController.turnNote
                summaryValue: root.isCricket ? String(root.turnMarks)
                    : root.showsTurnTotal ? "" : GameController.targetText
                summaryLabel: root.isCricket ? qsTr("Marks") : qsTr("Target")
                editable: root.inProgress && !GameController.bullOffActive
                onDartClicked: (index) => correctionDialog.openFor(index)
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                AppButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    text: qsTr("Board")
                    checkable: true
                    checked: root.inputMode === 0
                    onClicked: root.inputMode = 0
                }
                AppButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    text: qsTr("Keypad")
                    checkable: true
                    checked: root.inputMode === 1
                    onClicked: root.inputMode = 1
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: root.inputMode

                Item {
                    Dartboard {
                        // Big enough to tap a treble, no bigger.
                        anchors.centerIn: parent
                        width: Math.min(parent.width, parent.height, root.wide ? 560 : parent.width)
                        height: width
                        interactive: root.acceptsDarts
                        markers: GameController.currentTurnDarts
                        onHit: (sector, ring, distanceMm) => root.enterDart(sector, ring, distanceMm)
                    }
                }
                Keypad {
                    interactive: root.acceptsDarts
                    onHit: (sector, ring) => root.enterDart(sector, ring)
                }
            }

            // Board simulator controls (only while it's connected).
            RowLayout {
                Layout.fillWidth: true
                visible: DeviceController.simulatorConnected
                spacing: 6
                Label {
                    text: qsTr("Simulator")
                    color: Theme.colors.textMuted
                    font.pixelSize: Theme.fonts.sizeSmall
                    font.bold: true
                }
                AppButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    kind: AppButton.Flat
                    text: qsTr("Pull darts")
                    font.pixelSize: Theme.fonts.sizeSmall
                    onClicked: DeviceController.simulateTakeout()
                }
                AppButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    kind: AppButton.Flat
                    text: qsTr("Drop connection")
                    font.pixelSize: Theme.fonts.sizeSmall
                    // Out of range for 5 s: the first reconnect attempt fails.
                    onClicked: DeviceController.simulateConnectionLoss(5000)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                AppButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    text: qsTr("Undo")
                    enabled: GameController.canUndo
                    onClicked: GameController.undoLastThrow()
                }
                AppButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    visible: root.inputMode === 0 // the keypad has its own
                    text: qsTr("Miss")
                    enabled: root.acceptsDarts
                    onClicked: root.enterDart(0, GameController.Ring.Miss)
                }
                // Passes the turn on. Before the turn is complete it counts
                // the remaining darts as misses (bounce-outs etc.).
                AppButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    text: qsTr("Next")
                    kind: GameController.turnComplete ? AppButton.Primary : AppButton.Secondary
                    enabled: root.inProgress && !GameController.bullOffActive
                    onClicked: GameController.nextTurn()
                }
            }
        }
    }

    // --- Correcting one dart of the turn ----------------------------------
    Popup {
        id: correctionDialog

        property int dartIndex: -1
        readonly property var dart: dartIndex >= 0 && dartIndex < GameController.currentTurnDarts.length
            ? GameController.currentTurnDarts[dartIndex] : null

        function openFor(index) {
            dartIndex = index
            open()
        }

        anchors.centerIn: Overlay.overlay
        width: Math.min(root.width - 2 * Theme.spacing, 480)
        height: Math.min(root.height - 2 * Theme.spacing, 520)
        modal: true
        padding: Theme.padding
        background: Rectangle {
            radius: Theme.radius
            color: Theme.colors.surface
            border.color: Theme.colors.border
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: Theme.spacing
            Label {
                Layout.fillWidth: true
                text: correctionDialog.dart
                    ? qsTr("Dart %1 was %2 – what was it?").arg(correctionDialog.dartIndex + 1)
                        .arg(Theme.dartLabel(correctionDialog.dart.sector, correctionDialog.dart.ring))
                    : ""
                color: Theme.colors.text
                font.pixelSize: Theme.fonts.sizeMedium
                font.bold: true
                wrapMode: Text.WordWrap
            }
            Keypad {
                Layout.fillWidth: true
                Layout.fillHeight: true
                onHit: (sector, ring) => {
                    GameController.correctDart(correctionDialog.dartIndex, sector, ring)
                    correctionDialog.close()
                }
            }
            AppButton {
                Layout.fillWidth: true
                kind: AppButton.Flat
                text: qsTr("Cancel")
                onClicked: correctionDialog.close()
            }
        }
    }

    // --- Transient notices (bust, invalid hit, device errors) -------------
    Rectangle {
        id: toast

        function show(message, color) {
            toastLabel.text = message
            toast.color = color
            toastAnimation.restart()
        }

        // Centered over everything: a bust has to be noticed from the oche.
        anchors.centerIn: parent
        width: toastLabel.implicitWidth + 4 * Theme.padding
        height: toastLabel.implicitHeight + 2 * Theme.padding
        radius: height / 2
        opacity: 0
        visible: opacity > 0
        z: 10

        Label {
            id: toastLabel
            anchors.centerIn: parent
            color: "#ffffff"
            font.pixelSize: Theme.fonts.sizeXLarge
            font.bold: true
        }

        SequentialAnimation {
            id: toastAnimation
            NumberAnimation { target: toast; property: "opacity"; to: 1; duration: 120 }
            PauseAnimation { duration: 1400 }
            NumberAnimation { target: toast; property: "opacity"; to: 0; duration: 300 }
        }
    }

    // Enter = Next on a keyboard (notebook use).
    Shortcut {
        sequences: ["Return", "Enter"]
        enabled: root.inProgress && !resultOverlay.visible
        onActivated: GameController.nextTurn()
    }

    Connections {
        target: GameController
        function onHitIgnoredTurnComplete() {
            toast.show(qsTr("Turn complete – tap Next"), Qt.darker(Theme.colors.textMuted, 1.6))
        }
        function onBullOffDecided(playerName) {
            toast.show(qsTr("%1 starts").arg(playerName), Theme.colors.success)
        }
        function onBullOffTied(playerNames) {
            toast.show(qsTr("Tie – %1 again").arg(playerNames.join(", ")), Qt.darker(Theme.colors.warning, 1.25))
        }
        function onBust(playerIndex) {
            toast.show(qsTr("BUST – %1").arg(root.playerName(playerIndex)), Qt.darker(Theme.colors.warning, 1.25))
        }
        function onInvalidHit(sector, ring) {
            toast.show(qsTr("Invalid hit ignored"), Theme.colors.danger)
        }
        function onMatchSaveFailed() {
            saveErrorLabel.visible = true
        }
        function onMatchSaved(gameId) {
            saveErrorLabel.visible = false
        }
    }

    Connections {
        target: DeviceController
        // Remembered to tell a lost connection from one that never existed.
        property int previousState: DeviceController.connectionState

        function onDeviceErrorReceived(code, message) {
            // "Not sure about the last dart": marked on the dart's tile instead.
            if (code === 7 && !GameController.bullOffActive)
                return
            toast.show(qsTr("Board: %1").arg(message), Theme.colors.danger)
        }
        function onConnectionStateChanged() {
            const state = DeviceController.connectionState
            if (previousState === DeviceController.ConnectionState.Connected
                    && state !== DeviceController.ConnectionState.Connected)
                toast.show(qsTr("Board connection lost – reconnecting…"), Theme.colors.danger)
            else if (previousState !== DeviceController.ConnectionState.Connected
                     && state === DeviceController.ConnectionState.Connected)
                toast.show(qsTr("Board connected"), Qt.darker(Theme.colors.success, 1.2))
            previousState = state
        }
    }

    // --- Leg / set / match result overlay ----------------------------------
    Rectangle {
        id: resultOverlay

        readonly property bool legDone: root.gameState === GameController.GameState.LegFinished
        readonly property bool setDone: root.gameState === GameController.GameState.SetFinished
        readonly property bool matchDone: root.gameState === GameController.GameState.MatchFinished
        readonly property bool drawn: GameController.lastLegDrawn
        readonly property string winner: root.playerName(GameController.lastLegWinnerIndex)
        readonly property bool legWon: visible && !drawn

        anchors.fill: parent
        visible: legDone || setDone || matchDone
        color: Qt.rgba(0, 0, 0, 0.55)
        z: 5

        // Swallow clicks so nothing behind the overlay can be hit.
        MouseArea {
            anchors.fill: parent
        }

        SectionCard {
            id: resultCard
            anchors.centerIn: parent
            width: Math.min(parent.width - 2 * Theme.padding, 440)
            // A won leg glows green.
            border.color: resultOverlay.legWon ? Theme.colors.success : Theme.colors.border
            border.width: resultOverlay.legWon ? 2 : 1

            GlowFrame {
                parent: resultCard
                active: resultOverlay.legWon
                color: Theme.colors.success
            }

            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                color: resultOverlay.legWon ? Theme.colors.success : Theme.colors.text
                font.pixelSize: Theme.fonts.sizeXLarge
                font.bold: true
                text: {
                    if (resultOverlay.matchDone && !GameController.awaitingConfirmation)
                        return qsTr("Match saved")
                    if (resultOverlay.matchDone)
                        return qsTr("%1 wins the match!").arg(resultOverlay.winner)
                    if (resultOverlay.setDone)
                        return qsTr("%1 wins set %2").arg(resultOverlay.winner).arg(GameController.currentSet)
                    if (resultOverlay.drawn)
                        return qsTr("Leg %1 is a draw").arg(GameController.currentLeg)
                    return qsTr("%1 wins leg %2").arg(resultOverlay.winner).arg(GameController.currentLeg)
                }
            }

            // Standings
            Repeater {
                model: root.players
                RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: parent.modelData.name
                        color: Theme.colors.text
                        elide: Text.ElideRight
                    }
                    // The leg's final score, for games decided on points.
                    Label {
                        visible: root.gameType !== GameController.GameType.X01
                        text: parent.modelData.scoreText
                        color: Theme.colors.text
                        font.bold: true
                    }
                    Label {
                        text: root.multipleSets
                            ? qsTr("Sets %1 · Legs %2").arg(parent.modelData.setsWon).arg(parent.modelData.legsWon)
                            : qsTr("Legs %1").arg(parent.modelData.legsWon)
                        color: Theme.colors.textMuted
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                Layout.topMargin: Theme.spacing
                visible: GameController.awaitingConfirmation
                text: qsTr("Check the final dart before saving. Once saved, the match can't be changed any more.")
                color: Theme.colors.textMuted
                font.pixelSize: Theme.fonts.sizeSmall
                wrapMode: Text.WordWrap
            }
            Label {
                id: saveErrorLabel
                Layout.fillWidth: true
                visible: false
                text: qsTr("Saving failed. Please try again.")
                color: Theme.colors.danger
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Theme.spacing
                spacing: Theme.spacing

                AppButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    visible: GameController.canUndo
                    text: qsTr("Undo last dart")
                    onClicked: GameController.undoLastThrow()
                }
                AppButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    visible: resultOverlay.legDone || resultOverlay.setDone
                    kind: AppButton.Primary
                    text: resultOverlay.setDone ? qsTr("Next set")
                        : resultOverlay.drawn ? qsTr("Play again") : qsTr("Next leg")
                    onClicked: GameController.startNextLeg()
                }
                AppButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    visible: GameController.awaitingConfirmation
                    kind: AppButton.Primary
                    text: qsTr("Confirm & save")
                    onClicked: GameController.confirmMatchResult()
                }
                AppButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    visible: resultOverlay.matchDone && !GameController.awaitingConfirmation
                        && !TournamentController.playingMatch
                    text: qsTr("Home")
                    onClicked: root.backClicked()
                }
                AppButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    visible: resultOverlay.matchDone && !GameController.awaitingConfirmation
                        && !TournamentController.playingMatch
                    kind: AppButton.Primary
                    text: qsTr("Rematch")
                    onClicked: root.rematch()
                }
                // A tournament match: on to the tournament, no rematch.
                AppButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    visible: resultOverlay.matchDone && !GameController.awaitingConfirmation
                        && TournamentController.playingMatch
                    kind: AppButton.Primary
                    text: qsTr("Back to tournament")
                    onClicked: root.backClicked()
                }
            }
        }
    }

    Dialog {
        id: abandonDialog
        anchors.centerIn: Overlay.overlay
        width: Math.min(root.width - 2 * Theme.padding, 380)
        modal: true
        title: qsTr("Abandon this game?")
        standardButtons: Dialog.Yes | Dialog.Cancel

        Label {
            width: parent.width
            text: qsTr("The match is discarded and won't count in the statistics.")
            color: Theme.colors.text
            wrapMode: Text.WordWrap
        }

        onAccepted: {
            GameController.abandonGame()
            root.backClicked()
        }
    }
}
