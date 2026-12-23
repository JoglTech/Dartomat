import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// One tournament: what to play next, the group tables and the knockout
// bracket. Playing a match starts it as a normal game.
Page {
    id: root
    objectName: "tournamentPage"

    signal backClicked()
    signal matchStarted()

    readonly property bool wide: width >= Theme.wideBreakpoint
    readonly property var tournament: TournamentController.current
    readonly property bool loaded: tournament.id !== undefined
    readonly property bool hasGroups: loaded && tournament.groups.length > 0
    readonly property bool hasBracket: loaded && tournament.rounds.length > 0

    // 0 matches, 1 table(s), 2 bracket
    property int view: 0

    function play(number) {
        if (TournamentController.playMatch(number, SettingsController.bullOff))
            root.matchStarted()
        else
            playError.visible = true
    }

    background: Rectangle {
        color: Theme.colors.background
    }

    header: PageHeader {
        title: root.loaded ? root.tournament.name : ""
        subtitle: root.loaded
            ? qsTr("%1 · %2 · %3 of %4 played")
                .arg(root.tournament.formatName)
                .arg(Theme.gameDescription(root.tournament.gameType, root.tournament.gameOptions))
                .arg(root.tournament.played).arg(root.tournament.total)
            : ""
        onBackClicked: root.backClicked()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.padding
        spacing: Theme.padding
        visible: root.loaded

        // --- Winner -------------------------------------------------------
        Rectangle {
            visible: root.loaded && root.tournament.finished
            Layout.fillWidth: true
            implicitHeight: winnerColumn.implicitHeight + 2 * Theme.padding
            radius: Theme.radius
            color: Qt.darker(Theme.colors.success, 1.45)
            border.color: Theme.colors.success
            border.width: 2

            GlowFrame {
                active: parent.visible
                color: Theme.colors.success
            }

            ColumnLayout {
                id: winnerColumn
                anchors.centerIn: parent
                spacing: 2
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("WINNER")
                    color: "#ffffff"
                    opacity: 0.8
                    font.pixelSize: Theme.fonts.sizeSmall
                    font.bold: true
                    font.letterSpacing: 2
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: "★ " + (root.loaded ? root.tournament.winnerName : "") + " ★"
                    color: "#ffffff"
                    font.pixelSize: Theme.fonts.sizeXLarge
                    font.bold: true
                }
            }
        }

        // --- View switch --------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: [
                    { text: qsTr("Matches"), view: 0, shown: true },
                    { text: root.hasGroups && root.loaded && root.tournament.groups.length > 1 ? qsTr("Groups") : qsTr("Table"),
                      view: 1, shown: root.hasGroups },
                    { text: qsTr("Bracket"), view: 2, shown: root.hasBracket }
                ]
                AppButton {
                    required property var modelData
                    visible: modelData.shown
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    text: modelData.text
                    checkable: true
                    checked: root.view === modelData.view
                    kind: checked ? AppButton.Primary : AppButton.Secondary
                    onClicked: root.view = modelData.view
                }
            }
        }

        Label {
            id: playError
            Layout.fillWidth: true
            visible: false
            text: qsTr("This match can't be started (a player may have been deleted).")
            color: Theme.colors.danger
            wrapMode: Text.WordWrap
        }

        // --- Matches ------------------------------------------------------
        Flickable {
            visible: root.view === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: matchesColumn.implicitHeight
            clip: true
            ScrollBar.vertical: ScrollBar {}

            ColumnLayout {
                id: matchesColumn
                width: parent.width
                spacing: Theme.padding

                SectionCard {
                    Layout.fillWidth: true
                    visible: root.loaded && !root.tournament.finished
                    title: qsTr("Up next")

                    Label {
                        visible: root.loaded && root.tournament.nextMatches.length === 0
                        Layout.fillWidth: true
                        text: qsTr("Waiting for the matches before.")
                        color: Theme.colors.textMuted
                    }
                    Repeater {
                        model: root.loaded ? root.tournament.nextMatches : []
                        RowLayout {
                            id: nextRow
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: Theme.spacing
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("%1 v %2").arg(nextRow.modelData.nameA).arg(nextRow.modelData.nameB)
                                    color: Theme.colors.text
                                    font.bold: true
                                    elide: Text.ElideRight
                                }
                                Label {
                                    text: nextRow.modelData.stage
                                    color: Theme.colors.textMuted
                                    font.pixelSize: Theme.fonts.sizeSmall
                                }
                            }
                            AppButton {
                                kind: AppButton.Primary
                                text: qsTr("Play")
                                onClicked: root.play(nextRow.modelData.number)
                            }
                        }
                    }
                }

                SectionCard {
                    Layout.fillWidth: true
                    visible: root.loaded && root.tournament.groupMatches.length > 0
                    title: root.loaded && root.tournament.format === TournamentController.Format.League
                        ? qsTr("Fixtures") : qsTr("Group matches")

                    Repeater {
                        model: root.loaded ? root.tournament.groupMatches : []
                        MatchRow {
                            required property var modelData
                            Layout.fillWidth: true
                            match: modelData
                        }
                    }
                }

                SectionCard {
                    Layout.fillWidth: true
                    visible: root.hasBracket
                    title: qsTr("Knockout")

                    Repeater {
                        model: root.loaded ? root.tournament.rounds : []
                        ColumnLayout {
                            id: roundColumn
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 2
                            Label {
                                text: roundColumn.modelData.name
                                color: Theme.colors.textMuted
                                font.pixelSize: Theme.fonts.sizeSmall
                                font.bold: true
                            }
                            Repeater {
                                model: roundColumn.modelData.matches
                                MatchRow {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    visible: !modelData.bye
                                    match: modelData
                                    showStage: false
                                }
                            }
                        }
                    }
                }
            }
        }

        // --- Tables -------------------------------------------------------
        Flickable {
            visible: root.view === 1
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: tablesGrid.implicitHeight
            clip: true
            ScrollBar.vertical: ScrollBar {}

            GridLayout {
                id: tablesGrid
                width: parent.width
                columns: root.wide && root.loaded && root.tournament.groups.length > 1 ? 2 : 1
                columnSpacing: Theme.padding
                rowSpacing: Theme.padding

                Repeater {
                    model: root.hasGroups ? root.tournament.groups : []
                    SectionCard {
                        id: groupCard
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        title: modelData.name

                        StandingsRow { header: true; Layout.fillWidth: true }
                        Repeater {
                            model: groupCard.modelData.standings
                            StandingsRow {
                                required property var modelData
                                Layout.fillWidth: true
                                row: modelData
                            }
                        }
                        Label {
                            visible: root.loaded && root.tournament.advancePerGroup > 0
                            Layout.fillWidth: true
                            text: root.loaded ? qsTr("The top %1 go through to the knockout.").arg(root.tournament.advancePerGroup) : ""
                            color: Theme.colors.textMuted
                            font.pixelSize: Theme.fonts.sizeSmall
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
        }

        // --- Bracket ------------------------------------------------------
        Flickable {
            id: bracketView
            visible: root.view === 2
            Layout.fillWidth: true
            Layout.fillHeight: true
            readonly property int columnWidth: root.wide ? 210 : 150
            readonly property int slotHeight: 76
            readonly property int firstRoundCount: root.hasBracket ? root.tournament.rounds[0].matches.length : 0
            contentWidth: (root.hasBracket ? root.tournament.rounds.length : 0) * (columnWidth + Theme.padding)
            contentHeight: Math.max(firstRoundCount * slotHeight + 24, height)
            clip: true
            ScrollBar.vertical: ScrollBar {}
            ScrollBar.horizontal: ScrollBar {}

            Repeater {
                model: root.hasBracket ? root.tournament.rounds : []
                Item {
                    id: roundItem
                    required property int index
                    required property var modelData
                    x: index * (bracketView.columnWidth + Theme.padding)
                    width: bracketView.columnWidth
                    height: bracketView.contentHeight
                    // Below the round's name, each match centred in its share.
                    readonly property real slot: (height - 24) / Math.max(1, modelData.matches.length)

                    Label {
                        y: 0
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: roundItem.modelData.name
                        color: Theme.colors.textMuted
                        font.pixelSize: Theme.fonts.sizeSmall
                        font.bold: true
                        z: 1
                    }

                    // Lines from the two matches before into each match.
                    Repeater {
                        model: roundItem.index > 0 ? roundItem.modelData.matches : []
                        Item {
                            id: connector
                            required property int index
                            readonly property real halfSlot: roundItem.slot / 2
                            readonly property real lineTop: 24 + index * roundItem.slot + halfSlot / 2
                            readonly property real lineBottom: lineTop + halfSlot
                            readonly property real gap: Theme.padding
                            Rectangle { x: -connector.gap; y: connector.lineTop - 1; width: connector.gap / 2; height: 2; color: Theme.colors.border }
                            Rectangle { x: -connector.gap; y: connector.lineBottom - 1; width: connector.gap / 2; height: 2; color: Theme.colors.border }
                            Rectangle { x: -connector.gap / 2 - 1; y: connector.lineTop - 1; width: 2; height: connector.lineBottom - connector.lineTop + 2; color: Theme.colors.border }
                            Rectangle { x: -connector.gap / 2; y: (connector.lineTop + connector.lineBottom) / 2 - 1; width: connector.gap / 2; height: 2; color: Theme.colors.border }
                        }
                    }

                    Repeater {
                        model: roundItem.modelData.matches
                        BracketMatch {
                            required property int index
                            required property var modelData
                            width: roundItem.width
                            y: 24 + index * roundItem.slot + (roundItem.slot - height) / 2
                            match: modelData
                            onPlayClicked: root.play(modelData.number)
                        }
                    }
                }
            }
        }
    }

    // A match as one line: "Alice 3 : 1 Bob", with its stage.
    component MatchRow: RowLayout {
        id: matchRow
        property var match: ({})
        property bool showStage: true
        spacing: Theme.spacing

        Label {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            horizontalAlignment: Text.AlignRight
            text: matchRow.match.nameA || "–"
            color: matchRow.match.winnerSide === 1 ? Theme.colors.textMuted : Theme.colors.text
            font.bold: matchRow.match.winnerSide === 0
            elide: Text.ElideLeft
        }
        Rectangle {
            implicitWidth: 64
            implicitHeight: 28
            radius: 6
            color: matchRow.match.done ? Theme.colors.surfaceAlt
                : matchRow.match.playable ? "transparent" : "transparent"
            border.color: matchRow.match.playable ? Theme.colors.primary : "transparent"
            Label {
                anchors.centerIn: parent
                text: matchRow.match.done ? matchRow.match.scoreA + " : " + matchRow.match.scoreB : qsTr("v")
                color: Theme.colors.text
                font.bold: matchRow.match.done
                font.features: { "tnum": 1 }
            }
        }
        Label {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            text: matchRow.match.nameB || "–"
            color: matchRow.match.winnerSide === 0 ? Theme.colors.textMuted : Theme.colors.text
            font.bold: matchRow.match.winnerSide === 1
            elide: Text.ElideRight
        }
        Label {
            visible: matchRow.showStage && root.wide
            Layout.preferredWidth: 170
            text: matchRow.match.stage || ""
            color: Theme.colors.textMuted
            font.pixelSize: Theme.fonts.sizeSmall
            elide: Text.ElideRight
        }
    }

    // A line of a group table, or its header.
    component StandingsRow: RowLayout {
        id: standingsRow
        property var row: ({})
        property bool header: false
        readonly property color textColor: header ? Theme.colors.textMuted : Theme.colors.text
        spacing: 4

        Rectangle {
            Layout.preferredWidth: 4
            Layout.fillHeight: true
            radius: 2
            color: !standingsRow.header && standingsRow.row.advances ? Theme.colors.primary : "transparent"
        }
        Label {
            Layout.preferredWidth: 22
            text: standingsRow.header ? "#" : standingsRow.row.rank
            color: standingsRow.textColor
            font.pixelSize: Theme.fonts.sizeSmall
        }
        Label {
            Layout.fillWidth: true
            text: standingsRow.header ? qsTr("Player") : standingsRow.row.name
            color: standingsRow.textColor
            font.bold: !standingsRow.header && standingsRow.row.advances
            elide: Text.ElideRight
        }
        Repeater {
            model: [
                { title: qsTr("P"), key: "played", width: 26 },
                { title: qsTr("W"), key: "won", width: 26 },
                { title: qsTr("L"), key: "lost", width: 26 },
                { title: qsTr("Legs"), key: "legs", width: 56 },
                { title: qsTr("+/-"), key: "difference", width: 36 },
                { title: qsTr("Pts"), key: "points", width: 34 }
            ]
            Label {
                required property var modelData
                Layout.preferredWidth: modelData.width
                horizontalAlignment: Text.AlignRight
                text: standingsRow.header ? modelData.title
                    : modelData.key === "legs" ? standingsRow.row.legsFor + ":" + standingsRow.row.legsAgainst
                    : modelData.key === "difference" && standingsRow.row.difference > 0 ? "+" + standingsRow.row.difference
                    : standingsRow.row[modelData.key]
                color: standingsRow.textColor
                font.bold: !standingsRow.header && modelData.key === "points"
                font.pixelSize: standingsRow.header ? Theme.fonts.sizeSmall : Theme.fonts.sizeMedium
                font.features: { "tnum": 1 }
            }
        }
    }

    // A match box of the bracket: two lines, the winner highlighted.
    component BracketMatch: Rectangle {
        id: box
        property var match: ({})
        signal playClicked()

        implicitHeight: 60
        height: implicitHeight
        radius: Theme.radius
        color: Theme.colors.surface
        border.color: match.playable ? Theme.colors.primary : Theme.colors.border
        border.width: match.playable ? 2 : 1

        TapHandler {
            enabled: box.match.playable === true
            onTapped: box.playClicked()
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 6
            anchors.leftMargin: 10
            spacing: 0
            Repeater {
                model: [0, 1]
                RowLayout {
                    required property int modelData
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    readonly property string name: modelData === 0 ? box.match.nameA : box.match.nameB
                    readonly property bool winner: box.match.winnerSide === modelData
                    Label {
                        Layout.fillWidth: true
                        text: parent.name !== "" ? parent.name : box.match.bye ? qsTr("bye") : "–"
                        color: parent.name === "" ? Theme.colors.textMuted
                            : box.match.winnerSide >= 0 && !parent.winner ? Theme.colors.textMuted : Theme.colors.text
                        font.bold: parent.winner
                        font.italic: parent.name === ""
                        elide: Text.ElideRight
                    }
                    Label {
                        visible: box.match.done === true
                        text: modelData === 0 ? box.match.scoreA : box.match.scoreB
                        color: parent.winner ? Theme.colors.success : Theme.colors.textMuted
                        font.bold: true
                        font.features: { "tnum": 1 }
                    }
                }
            }
        }
        Label {
            visible: box.match.playable === true
            anchors.right: parent.right
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Play ›")
            color: Theme.colors.primary
            font.bold: true
            font.pixelSize: Theme.fonts.sizeSmall
        }
    }
}
