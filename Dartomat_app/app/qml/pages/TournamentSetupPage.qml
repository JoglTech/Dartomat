import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// A new local tournament: name, format, players (seeded in the order they
// are picked, or drawn at random), and the game every match is played with.
Page {
    id: root

    signal backClicked()
    signal tournamentCreated()

    readonly property bool wide: width >= Theme.wideBreakpoint

    property string name: qsTr("Tournament %1").arg(TournamentController.tournaments.length + 1)
    property int format: TournamentController.Format.Knockout
    property int groupCount: 2
    property int advancePerGroup: 2
    property bool shuffle: true
    // Storage ids in seed order.
    property var lineUp: []
    property int gameType: GameController.GameType.X01
    property var options: Theme.defaultGameOptions(gameType)

    readonly property bool groups: format === TournamentController.Format.GroupsKnockout
    readonly property string problem: TournamentController.checkSetup(format, lineUp.length, groupCount, advancePerGroup)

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
        toggle(id)
    }

    function create() {
        const id = TournamentController.createTournament(name, format, lineUp, gameType, options,
                                                         groupCount, advancePerGroup, shuffle)
        if (id >= 0)
            root.tournamentCreated()
        else
            createError.visible = true
    }

    background: Rectangle {
        color: Theme.colors.background
    }

    header: PageHeader {
        title: qsTr("New tournament")
        onBackClicked: root.backClicked()
    }

    footer: Rectangle {
        implicitHeight: createButton.implicitHeight + 2 * Theme.spacing
        color: Theme.colors.surface
        AppButton {
            id: createButton
            anchors.fill: parent
            anchors.margins: Theme.spacing
            kind: AppButton.Primary
            enabled: root.problem === ""
            text: root.problem !== "" ? root.problem
                : qsTr("Start %1 · %2 players").arg(TournamentController.formatName(root.format)).arg(root.lineUp.length)
            onClicked: root.create()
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

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 1
                spacing: Theme.padding

                // --- Name and format ------------------------------------
                SectionCard {
                    Layout.fillWidth: true
                    title: qsTr("Tournament")

                    TextField {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.touchTarget
                        placeholderText: qsTr("Name")
                        text: root.name
                        onTextEdited: root.name = text
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 3
                        columnSpacing: 6
                        Repeater {
                            model: [TournamentController.Format.Knockout, TournamentController.Format.League,
                                    TournamentController.Format.GroupsKnockout]
                            AppButton {
                                required property int modelData
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                text: modelData === TournamentController.Format.GroupsKnockout
                                    ? qsTr("Groups + KO") : TournamentController.formatName(modelData)
                                font.pixelSize: text.length > 12 ? Theme.fonts.sizeSmall : Theme.fonts.sizeMedium
                                checkable: true
                                checked: root.format === modelData
                                kind: checked ? AppButton.Primary : AppButton.Secondary
                                onClicked: root.format = modelData
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: root.format === TournamentController.Format.Knockout
                            ? qsTr("Lose once and you're out. Top seeds get a bye when the field isn't 4, 8, 16...")
                            : root.format === TournamentController.Format.League
                            ? qsTr("Everybody plays everybody once. 2 points per win; level on points, the leg difference, then legs won, then their match decides.")
                            : qsTr("Round-robin groups first, then the best of each group play a knockout. Group winners meet runners-up of another group.")
                        color: Theme.colors.textMuted
                        font.pixelSize: Theme.fonts.sizeSmall
                        wrapMode: Text.WordWrap
                    }

                    GridLayout {
                        visible: root.groups
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: Theme.padding
                        Label { text: qsTr("Groups"); color: Theme.colors.text }
                        SpinBox {
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.touchTarget
                            from: 2
                            to: 16
                            value: root.groupCount
                            onValueModified: root.groupCount = value
                        }
                        Label { text: qsTr("Go through per group"); color: Theme.colors.text }
                        SpinBox {
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.touchTarget
                            from: 1
                            to: 8
                            value: root.advancePerGroup
                            onValueModified: root.advancePerGroup = value
                        }
                    }

                    AppSwitch {
                        Layout.fillWidth: true
                        text: qsTr("Random draw (off: seeded in the order picked)")
                        checked: root.shuffle
                        onToggled: root.shuffle = checked
                    }
                }

                // --- Players --------------------------------------------
                SectionCard {
                    Layout.fillWidth: true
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

                    GridLayout {
                        Layout.fillWidth: true
                        columns: root.wide ? 2 : 1
                        columnSpacing: Theme.spacing
                        rowSpacing: 0
                        Repeater {
                            model: PlayerController.players
                            CheckBox {
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.preferredHeight: Theme.touchTarget
                                text: modelData.name
                                checked: root.lineUp.indexOf(modelData.id) >= 0
                                onToggled: root.toggle(modelData.id)
                            }
                        }
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 1
                spacing: Theme.padding

                // --- Seeding --------------------------------------------
                SectionCard {
                    Layout.fillWidth: true
                    visible: !root.shuffle
                    title: qsTr("Seeding")

                    Label {
                        visible: root.lineUp.length === 0
                        Layout.fillWidth: true
                        text: qsTr("Tick players to add them. The first is the top seed.")
                        color: Theme.colors.textMuted
                        wrapMode: Text.WordWrap
                    }
                    Repeater {
                        model: root.lineUp
                        RowLayout {
                            id: seedRow
                            required property int index
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: Theme.spacing
                            Label {
                                text: String(seedRow.index + 1) + "."
                                color: Theme.colors.textMuted
                                Layout.preferredWidth: 28
                            }
                            Label {
                                Layout.fillWidth: true
                                text: root.nameOf(seedRow.modelData)
                                color: Theme.colors.text
                                elide: Text.ElideRight
                            }
                            AppButton {
                                kind: AppButton.Flat
                                text: "↑"
                                enabled: seedRow.index > 0
                                Accessible.name: qsTr("Move up")
                                onClicked: root.move(seedRow.index, -1)
                            }
                            AppButton {
                                kind: AppButton.Flat
                                text: "↓"
                                enabled: seedRow.index < root.lineUp.length - 1
                                Accessible.name: qsTr("Move down")
                                onClicked: root.move(seedRow.index, 1)
                            }
                        }
                    }
                }

                // --- Game -----------------------------------------------
                SectionCard {
                    Layout.fillWidth: true
                    title: qsTr("Game of every match")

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
                                onClicked: {
                                    root.gameType = modelData
                                    root.options = Theme.defaultGameOptions(modelData)
                                }
                            }
                        }
                    }

                    GameOptionsEditor {
                        Layout.fillWidth: true
                        gameType: root.gameType
                        options: root.options
                        onOptionsEdited: (options) => root.options = options
                    }

                    Label {
                        id: createError
                        Layout.fillWidth: true
                        visible: false
                        text: qsTr("The tournament couldn't be created.")
                        color: Theme.colors.danger
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }
}
