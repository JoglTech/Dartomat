import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// Game setup: manage the player roster, pick the line-up (in throwing
// order), the game and its options, then start.
Page {
    id: root

    signal backClicked()
    signal gameStarted()
    signal settingsClicked()

    readonly property bool wide: width >= Theme.wideBreakpoint

    // Storage ids of the selected players, in throwing order.
    property var lineUp: []

    property int gameType: SettingsController.lastGameType
    property var options: optionsFor(gameType)
    readonly property int minPlayers: gameType === GameController.GameType.Killer ? 2 : 1

    // X01 starts from the defaults in Settings; the other games from the
    // options they were last played with.
    function optionsFor(type) {
        const options = Theme.defaultGameOptions(type)
        if (type !== GameController.GameType.X01) {
            const remembered = SettingsController.lastGameOptions[String(type)]
            if (remembered)
                Object.assign(options, remembered)
        }
        return options
    }

    function chooseGame(type) {
        gameType = type
        options = optionsFor(type)
    }

    function nameOf(playerId) {
        for (const player of PlayerController.players) {
            if (player.id === playerId)
                return player.name
        }
        return ""
    }

    function toggle(playerId) {
        const ids = lineUp.slice()
        const index = ids.indexOf(playerId)
        if (index >= 0)
            ids.splice(index, 1)
        else
            ids.push(playerId)
        lineUp = ids
    }

    function move(index, delta) {
        const target = index + delta
        if (target < 0 || target >= lineUp.length)
            return
        const ids = lineUp.slice()
        const moved = ids.splice(index, 1)[0]
        ids.splice(target, 0, moved)
        lineUp = ids
    }

    function addPlayer() {
        const id = PlayerController.addPlayer(newPlayerField.text)
        if (id < 0) {
            addError.visible = true
            return
        }
        addError.visible = false
        newPlayerField.clear()
        toggle(id) // a newly added player is most likely about to play
    }

    function start() {
        const bullOff = SettingsController.bullOff && lineUp.length >= 2
        if (!(bullOff ? GameController.startBullOff(lineUp, gameType, options)
                      : GameController.startMatch(lineUp, gameType, options)))
            return
        SettingsController.lastGameType = gameType
        if (gameType !== GameController.GameType.X01) {
            const remembered = Object.assign({}, SettingsController.lastGameOptions)
            remembered[String(gameType)] = options
            SettingsController.lastGameOptions = remembered
        }
        root.gameStarted()
    }

    Component.onCompleted: {
        // Pre-select the previous line-up, minus players deleted since.
        const ids = []
        for (const value of SettingsController.lastPlayerIds) {
            const id = Number(value)
            if (nameOf(id).length > 0 && ids.indexOf(id) < 0)
                ids.push(id)
        }
        lineUp = ids
    }

    background: Rectangle {
        color: Theme.colors.background
    }

    header: PageHeader {
        title: qsTr("New game")
        onBackClicked: root.backClicked()
        ConnectionIndicator {
            compact: !root.wide
            onClicked: root.settingsClicked()
        }
    }

    footer: Rectangle {
        implicitHeight: startButton.implicitHeight + 2 * Theme.spacing
        color: Theme.colors.surface

        AppButton {
            id: startButton
            anchors.fill: parent
            anchors.margins: Theme.spacing
            kind: AppButton.Primary
            enabled: root.lineUp.length >= root.minPlayers
            text: root.lineUp.length === 0 ? qsTr("Select at least one player")
                : root.lineUp.length < root.minPlayers
                    ? qsTr("%1 needs at least %2 players").arg(Theme.gameTypeName(root.gameType)).arg(root.minPlayers)
                : root.lineUp.length === 1 ? qsTr("Start solo %1").arg(Theme.gameTypeName(root.gameType))
                : qsTr("Start %1 · %2 players").arg(Theme.gameTypeName(root.gameType)).arg(root.lineUp.length)
            onClicked: root.start()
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

            // --- Roster -------------------------------------------------
            SectionCard {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 1
                title: qsTr("Players")

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spacing
                    TextField {
                        id: newPlayerField
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.touchTarget
                        placeholderText: qsTr("New player name")
                        onAccepted: root.addPlayer()
                        onTextChanged: addError.visible = false
                    }
                    AppButton {
                        text: qsTr("Add")
                        enabled: newPlayerField.text.trim().length > 0
                        onClicked: root.addPlayer()
                    }
                }
                Label {
                    id: addError
                    visible: false
                    text: qsTr("That name is empty or already taken.")
                    color: Theme.colors.danger
                    font.pixelSize: Theme.fonts.sizeSmall
                }

                Label {
                    visible: PlayerController.players.length === 0
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.spacing
                    text: qsTr("No players yet. Add the first one above.")
                    color: Theme.colors.textMuted
                    wrapMode: Text.WordWrap
                }

                Repeater {
                    model: PlayerController.players

                    RowLayout {
                        id: rosterRow
                        required property var modelData
                        readonly property int order: root.lineUp.indexOf(modelData.id)

                        Layout.fillWidth: true
                        spacing: Theme.spacing

                        CheckBox {
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.touchTarget
                            text: rosterRow.modelData.name
                            checked: rosterRow.order >= 0
                            onToggled: root.toggle(rosterRow.modelData.id)
                        }
                        AppButton {
                            kind: AppButton.Flat
                            text: qsTr("Rename")
                            font.pixelSize: Theme.fonts.sizeSmall
                            onClicked: renameDialog.openFor(rosterRow.modelData.id, rosterRow.modelData.name)
                        }
                        AppButton {
                            kind: AppButton.Flat
                            text: qsTr("Delete")
                            textColor: Theme.colors.danger
                            font.pixelSize: Theme.fonts.sizeSmall
                            onClicked: deleteDialog.openFor(rosterRow.modelData.id, rosterRow.modelData.name)
                        }
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 1
                spacing: Theme.padding

                // --- Throwing order -------------------------------------
                SectionCard {
                    Layout.fillWidth: true
                    title: qsTr("Throwing order")

                    Label {
                        visible: root.lineUp.length === 0
                        Layout.fillWidth: true
                        text: qsTr("Tick players on the list to add them.")
                        color: Theme.colors.textMuted
                        wrapMode: Text.WordWrap
                    }

                    Repeater {
                        model: root.lineUp

                        RowLayout {
                            id: orderRow
                            required property int index
                            required property var modelData

                            Layout.fillWidth: true
                            spacing: Theme.spacing

                            Rectangle {
                                implicitWidth: 28
                                implicitHeight: 28
                                radius: 14
                                color: orderRow.index === 0 ? Theme.colors.primary : Theme.colors.surfaceAlt
                                Label {
                                    anchors.centerIn: parent
                                    text: orderRow.index + 1
                                    color: orderRow.index === 0 ? Theme.colors.primaryText : Theme.colors.text
                                    font.bold: true
                                }
                            }
                            Label {
                                Layout.fillWidth: true
                                text: root.nameOf(orderRow.modelData)
                                color: Theme.colors.text
                                elide: Text.ElideRight
                            }
                            AppButton {
                                kind: AppButton.Flat
                                text: "↑"
                                enabled: orderRow.index > 0
                                Accessible.name: qsTr("Move up")
                                onClicked: root.move(orderRow.index, -1)
                            }
                            AppButton {
                                kind: AppButton.Flat
                                text: "↓"
                                enabled: orderRow.index < root.lineUp.length - 1
                                Accessible.name: qsTr("Move down")
                                onClicked: root.move(orderRow.index, 1)
                            }
                            AppButton {
                                kind: AppButton.Flat
                                text: "✕"
                                Accessible.name: qsTr("Remove from game")
                                onClicked: root.toggle(orderRow.modelData)
                            }
                        }
                    }
                }

                // --- Game ---------------------------------------------------
                SectionCard {
                    Layout.fillWidth: true
                    title: qsTr("Game")

                    GridLayout {
                        Layout.fillWidth: true
                        columns: root.wide ? 4 : 2
                        columnSpacing: 6
                        rowSpacing: 6
                        Repeater {
                            model: Theme.gameTypes
                            AppButton {
                                required property int modelData
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                text: Theme.gameTypeName(modelData)
                                font.pixelSize: text.length > 12 ? Theme.fonts.sizeSmall : Theme.fonts.sizeMedium
                                checkable: true
                                checked: root.gameType === modelData
                                kind: checked ? AppButton.Primary : AppButton.Secondary
                                onClicked: root.chooseGame(modelData)
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: Theme.gameRules(root.gameType)
                        color: Theme.colors.textMuted
                        font.pixelSize: Theme.fonts.sizeSmall
                        wrapMode: Text.WordWrap
                    }
                }

                // --- Options of the game ------------------------------------
                SectionCard {
                    Layout.fillWidth: true
                    title: qsTr("%1 options").arg(Theme.gameTypeName(root.gameType))

                    GameOptionsEditor {
                        Layout.fillWidth: true
                        gameType: root.gameType
                        options: root.options
                        onOptionsEdited: (options) => root.options = options
                    }

                    AppSwitch {
                        Layout.fillWidth: true
                        text: qsTr("Bull-off: closest to the bull starts")
                        checked: SettingsController.bullOff
                        onToggled: SettingsController.bullOff = checked
                    }
                }
            }
        }
    }

    Dialog {
        id: renameDialog

        property int playerId: -1

        function openFor(id, name) {
            playerId = id
            renameField.text = name
            renameError.visible = false
            open()
            renameField.forceActiveFocus()
            renameField.selectAll()
        }

        anchors.centerIn: Overlay.overlay
        width: Math.min(root.width - 2 * Theme.padding, 380)
        modal: true
        title: qsTr("Rename player")
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            TextField {
                id: renameField
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.touchTarget
                onAccepted: renameDialog.accept()
            }
            Label {
                id: renameError
                visible: false
                text: qsTr("That name is empty or already taken.")
                color: Theme.colors.danger
                font.pixelSize: Theme.fonts.sizeSmall
            }
        }

        onAccepted: {
            if (!PlayerController.renamePlayer(playerId, renameField.text)) {
                renameError.visible = true
                open() // keep it open so the name can be fixed
            }
        }
    }

    Dialog {
        id: deleteDialog

        property int playerId: -1
        property string playerName

        function openFor(id, name) {
            playerId = id
            playerName = name
            open()
        }

        anchors.centerIn: Overlay.overlay
        width: Math.min(root.width - 2 * Theme.padding, 380)
        modal: true
        title: qsTr("Delete %1?").arg(playerName)
        standardButtons: Dialog.Yes | Dialog.Cancel

        Label {
            width: parent.width
            text: qsTr("Their past games stay in the history.")
            color: Theme.colors.text
            wrapMode: Text.WordWrap
        }

        onAccepted: {
            if (root.lineUp.indexOf(playerId) >= 0)
                root.toggle(playerId)
            PlayerController.removePlayer(playerId)
        }
    }
}
