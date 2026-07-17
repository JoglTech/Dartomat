import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: root

    width: 1280
    height: 860
    visible: true
    title: "Dartomat"

    property int step: 0
    property string selectedGame: ""
    property int selectedStartScore: 501
    property string selectedPlayerName: ""
    property string statusMessage: "Wähle einen Spielmodus"

    readonly property color bgTop: "#04131b"
    readonly property color bgBottom: "#071f24"
    readonly property color cardBg: "#0e1d25"
    readonly property color cardEdge: "#20333d"
    readonly property color accent: "#18c6b5"
    readonly property color accentAlt: "#45d96a"
    readonly property color textStrong: "#eef7f8"
    readonly property color textMuted: "#94a3ad"

    ListModel {
        id: players
    }

    background: Rectangle {
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.bgTop }
            GradientStop { position: 1.0; color: root.bgBottom }
        }
    }

    function modeTitle(mode) {
        if (mode === "301") return "301"
        if (mode === "501") return "501"
        if (mode === "Cricket") return "Cricket"
        if (mode === "Around the Clock") return "Around the Clock"
        return "Shanghai"
    }

    function modeSubtitle(mode) {
        if (mode === "301") return "Schneller Einstieg mit kurzem X01-Format."
        if (mode === "501") return "Der klassische Standard für die meisten Dartabende."
        if (mode === "Cricket") return "Taktisches Zielspiel auf die Zahlen 15 bis 20 und Bull."
        if (mode === "Around the Clock") return "Zahlen der Reihe nach treffen und abhaken."
        return "Mischmodus mit Zahlen, Treffern und spannendem Finish."
    }

    function modeStartScore(mode) {
        if (mode === "301") return 301
        if (mode === "501") return 501
        return 501
    }

    function accentForMode(mode) {
        if (mode === "301") return "#18c6b5"
        if (mode === "501") return "#45d96a"
        if (mode === "Cricket") return "#4ade80"
        if (mode === "Around the Clock") return "#22d3ee"
        return "#34d399"
    }

    function chooseMode(mode) {
        selectedGame = mode
        selectedStartScore = modeStartScore(mode)
        statusMessage = modeTitle(mode) + " ausgewählt"
        step = 1
    }

    function addPlayer() {
        const name = playerNameField.text.trim()
        if (name.length === 0)
            return

        players.append({
            name: name,
            score: 0,
            darts: 0,
            active: players.count === 0
        })

        if (selectedPlayerName.length === 0)
            selectedPlayerName = name

        playerNameField.text = ""
        statusMessage = name + " hinzugefügt"
    }

    function removePlayer(index) {
        if (index < 0 || index >= players.count)
            return

        const removedName = players.get(index).name
        const wasSelected = selectedPlayerName === removedName
        players.remove(index)

        if (players.count === 0) {
            selectedPlayerName = ""
        } else if (wasSelected) {
            selectedPlayerName = players.get(0).name
        }

        statusMessage = removedName + " entfernt"
    }

    function currentPlayerIndex() {
        for (let i = 0; i < players.count; ++i) {
            if (players.get(i).name === selectedPlayerName)
                return i
        }
        return -1
    }

    function initializeMatch() {
        if (players.count === 0)
            return

        for (let i = 0; i < players.count; ++i) {
            players.setProperty(i, "score", selectedStartScore)
            players.setProperty(i, "darts", 0)
            players.setProperty(i, "active", i === 0)
        }

        selectedPlayerName = players.get(0).name
        statusMessage = "Match gestartet: " + modeTitle(selectedGame)
        step = 2
    }

    function applyPoints() {
        const index = currentPlayerIndex()
        const value = parseInt(pointsField.text)

        if (index < 0 || isNaN(value) || value <= 0)
            return

        const currentScore = players.get(index).score
        const nextScore = Math.max(0, currentScore - value)
        players.setProperty(index, "score", nextScore)
        players.setProperty(index, "darts", players.get(index).darts + 3)

        statusMessage = players.get(index).name + " wirft " + value + " Punkte"
        pointsField.text = ""
    }

    function nextPlayer() {
        if (players.count === 0)
            return

        const index = currentPlayerIndex()
        const nextIndex = index < 0 ? 0 : (index + 1) % players.count
        selectedPlayerName = players.get(nextIndex).name
        statusMessage = "Am Zug: " + selectedPlayerName
    }

    function backOneStep() {
        if (step > 0)
            step -= 1
    }

    function restartFlow() {
        players.clear()
        selectedGame = ""
        selectedPlayerName = ""
        selectedStartScore = 501
        statusMessage = "Wähle einen Spielmodus"
        step = 0
    }

    header: ToolBar {
        height: 76
        background: Rectangle {
            color: Qt.rgba(0.03, 0.08, 0.10, 0.94)
            border.color: Qt.rgba(255, 255, 255, 0.06)
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            spacing: 16

            Rectangle {
                width: 42
                height: 42
                radius: 21
                color: root.accent

                Rectangle {
                    width: 18
                    height: 18
                    radius: 9
                    anchors.centerIn: parent
                    color: "#031219"
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Label {
                    text: "Dartomat"
                    color: root.textStrong
                    font.pixelSize: 22
                    font.bold: true
                }

                Label {
                    text: statusMessage
                    color: root.textMuted
                }
            }

            RowLayout {
                spacing: 8

                Repeater {
                    model: ["Modus", "Spieler", "Match"]

                    delegate: Rectangle {
                        width: 88
                        height: 30
                        radius: 15
                        color: index === root.step ? root.accent : Qt.rgba(255, 255, 255, 0.07)
                        border.color: index === root.step ? root.accent : Qt.rgba(255, 255, 255, 0.10)

                        Label {
                            anchors.centerIn: parent
                            text: modelData
                            color: index === root.step ? "#04131b" : root.textMuted
                            font.pixelSize: 13
                            font.bold: true
                        }
                    }
                }
            }

            Button {
                text: "Neu starten"
                onClicked: restartFlow()
                background: Rectangle {
                    radius: 14
                    color: Qt.rgba(255, 255, 255, 0.07)
                    border.color: Qt.rgba(255, 255, 255, 0.12)
                }
                contentItem: Label {
                    text: parent.text
                    color: root.textStrong
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    font.pixelSize: 14
                    font.bold: true
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 18

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 132
            radius: 24
            color: Qt.rgba(7, 20, 26, 0.88)
            border.color: Qt.rgba(255, 255, 255, 0.08)

            RowLayout {
                anchors.fill: parent
                anchors.margins: 22
                spacing: 20

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Label {
                        text: "Dartomat"
                        color: root.textStrong
                        font.pixelSize: 34
                        font.bold: true
                    }

                    Label {
                        text: "Autodarts-inspiriert: dunkles Dashboard, klare Schritte und ein ruhiger Fokus auf das Match."
                        color: root.textMuted
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }

                ColumnLayout {
                    spacing: 8
                    Layout.alignment: Qt.AlignVCenter

                    Rectangle {
                        width: 210
                        height: 42
                        radius: 21
                        color: Qt.rgba(24, 198, 181, 0.18)
                        border.color: Qt.rgba(24, 198, 181, 0.30)

                        Label {
                            anchors.centerIn: parent
                            text: selectedGame === "" ? "Noch kein Modus gewählt" : modeTitle(selectedGame) + " aktiv"
                            color: root.textStrong
                            font.bold: true
                        }
                    }

                    Label {
                        text: selectedGame === "" ? "" : modeSubtitle(selectedGame)
                        color: root.textMuted
                        wrapMode: Text.WordWrap
                        horizontalAlignment: Text.AlignRight
                        width: 210
                    }
                }
            }
        }

        StackLayout {
            id: flow
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.step

            Page {
                background: Rectangle { color: "transparent" }

                ScrollView {
                    anchors.fill: parent
                    clip: true

                    ColumnLayout {
                        width: Math.max(root.width - 40, 920)
                        spacing: 18

                        Rectangle {
                            Layout.fillWidth: true
                            radius: 22
                            color: root.cardBg
                            border.color: root.cardEdge
                            implicitHeight: 150

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 20
                                spacing: 18

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Label {
                                        text: "Spielmodus wählen"
                                        color: root.textStrong
                                        font.pixelSize: 24
                                        font.bold: true
                                    }

                                    Label {
                                        text: "Wähle zuerst den klassischen Modus. Danach kommen die Spieler und dann das Match."
                                        color: root.textMuted
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }

                                Button {
                                    text: "Weiter zu Spielern"
                                    enabled: selectedGame !== ""
                                    onClicked: step = 1
                                    background: Rectangle {
                                        radius: 16
                                        color: selectedGame !== "" ? root.accentAlt : Qt.rgba(255, 255, 255, 0.08)
                                    }
                                    contentItem: Label {
                                        text: parent.text
                                        color: selectedGame !== "" ? "#031219" : root.textMuted
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        font.pixelSize: 14
                                        font.bold: true
                                    }
                                }
                            }
                        }

                        GridLayout {
                            Layout.fillWidth: true
                            columns: root.width < 900 ? 1 : 2
                            rowSpacing: 16
                            columnSpacing: 16

                            Repeater {
                                model: ["301", "501", "Cricket", "Around the Clock"]

                                delegate: Rectangle {
                                    Layout.fillWidth: true
                                    radius: 20
                                    color: selectedGame === modelData ? Qt.rgba(24, 198, 181, 0.14) : root.cardBg
                                    border.color: selectedGame === modelData ? root.accent : root.cardEdge
                                    implicitHeight: 176

                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: chooseMode(modelData)
                                    }

                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.margins: 18
                                        spacing: 10

                                        RowLayout {
                                            Layout.fillWidth: true

                                            Label {
                                                text: modeTitle(modelData)
                                                color: root.textStrong
                                                font.pixelSize: 22
                                                font.bold: true
                                                Layout.fillWidth: true
                                            }

                                            Rectangle {
                                                width: 12
                                                height: 12
                                                radius: 6
                                                color: accentForMode(modelData)
                                            }
                                        }

                                        Label {
                                            text: modeSubtitle(modelData)
                                            color: root.textMuted
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }

                                        Rectangle {
                                            Layout.fillWidth: true
                                            radius: 14
                                            color: Qt.rgba(255, 255, 255, 0.04)
                                            implicitHeight: 54

                                            RowLayout {
                                                anchors.fill: parent
                                                anchors.margins: 12

                                                Label {
                                                    text: modelData === "Cricket" ? "Taktisches Zielspiel" : "X01- oder Klassik-Modus"
                                                    color: root.textMuted
                                                    Layout.fillWidth: true
                                                }

                                                Label {
                                                    text: selectedGame === modelData ? "Ausgewählt" : "Antippen"
                                                    color: selectedGame === modelData ? root.accentAlt : root.accent
                                                    font.bold: true
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Page {
                background: Rectangle { color: "transparent" }

                ScrollView {
                    anchors.fill: parent
                    clip: true

                    ColumnLayout {
                        width: Math.max(root.width - 40, 920)
                        spacing: 18

                        Rectangle {
                            Layout.fillWidth: true
                            radius: 22
                            color: root.cardBg
                            border.color: root.cardEdge
                            implicitHeight: 182

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 20
                                spacing: 14

                                RowLayout {
                                    Layout.fillWidth: true

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 6

                                        Label {
                                            text: "Spieler eintragen"
                                            color: root.textStrong
                                            font.pixelSize: 24
                                            font.bold: true
                                        }

                                        Label {
                                            text: selectedGame === "" ? "Wähle zuerst einen Modus." : modeTitle(selectedGame) + " ist aktiv. Jetzt die Spieler anlegen."
                                            color: root.textMuted
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                    }

                                    ColumnLayout {
                                        spacing: 8

                                        Button {
                                            text: "Zurück"
                                            onClicked: backOneStep()
                                            background: Rectangle {
                                                radius: 16
                                                color: Qt.rgba(255, 255, 255, 0.08)
                                            }
                                            contentItem: Label {
                                                text: parent.text
                                                color: root.textStrong
                                                horizontalAlignment: Text.AlignHCenter
                                                verticalAlignment: Text.AlignVCenter
                                                font.pixelSize: 14
                                                font.bold: true
                                            }
                                        }

                                        Button {
                                            text: "Zum Match"
                                            enabled: players.count > 0
                                            onClicked: initializeMatch()
                                            background: Rectangle {
                                                radius: 16
                                                color: players.count > 0 ? root.accentAlt : Qt.rgba(255, 255, 255, 0.08)
                                            }
                                            contentItem: Label {
                                                text: parent.text
                                                color: players.count > 0 ? "#031219" : root.textMuted
                                                horizontalAlignment: Text.AlignHCenter
                                                verticalAlignment: Text.AlignVCenter
                                                font.pixelSize: 14
                                                font.bold: true
                                            }
                                        }
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10

                                    TextField {
                                        id: playerNameField
                                        Layout.fillWidth: true
                                        placeholderText: "Spielername eingeben"
                                        onAccepted: addPlayer()
                                    }

                                    Button {
                                        text: "Hinzufügen"
                                        onClicked: addPlayer()
                                        background: Rectangle {
                                            radius: 16
                                            color: root.accent
                                        }
                                        contentItem: Label {
                                            text: parent.text
                                            color: "#031219"
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                            font.pixelSize: 14
                                            font.bold: true
                                        }
                                    }
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            radius: 22
                            color: root.cardBg
                            border.color: root.cardEdge
                            implicitHeight: 420

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 12

                                RowLayout {
                                    Layout.fillWidth: true

                                    Label {
                                        text: "Spielerliste"
                                        color: root.textStrong
                                        font.pixelSize: 20
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }

                                    Label {
                                        text: players.count + " Spieler"
                                        color: root.textMuted
                                    }
                                }

                                ListView {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    clip: true
                                    spacing: 10
                                    model: players

                                    delegate: Rectangle {
                                        width: ListView.view.width
                                        height: 64
                                        radius: 18
                                        color: name === selectedPlayerName ? Qt.rgba(24, 198, 181, 0.16) : Qt.rgba(255, 255, 255, 0.04)
                                        border.color: name === selectedPlayerName ? root.accent : Qt.rgba(255, 255, 255, 0.08)

                                        MouseArea {
                                            anchors.fill: parent
                                            onClicked: selectedPlayerName = name
                                        }

                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.margins: 14
                                            spacing: 12

                                            Rectangle {
                                                width: 36
                                                height: 36
                                                radius: 18
                                                color: name === selectedPlayerName ? root.accent : Qt.rgba(255, 255, 255, 0.12)

                                                Label {
                                                    anchors.centerIn: parent
                                                    text: name.length > 0 ? name.charAt(0).toUpperCase() : "?"
                                                    color: "#031219"
                                                    font.bold: true
                                                }
                                            }

                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 2

                                                Label {
                                                    text: name
                                                    color: root.textStrong
                                                    font.pixelSize: 16
                                                    font.bold: true
                                                }

                                                Label {
                                                    text: name === selectedPlayerName ? "Ausgewählt" : "Tippen, um auszuwählen"
                                                    color: root.textMuted
                                                }
                                            }

                                            Button {
                                                text: "Entfernen"
                                                onClicked: root.removePlayer(index)
                                                background: Rectangle {
                                                    radius: 14
                                                    color: Qt.rgba(255, 255, 255, 0.06)
                                                }
                                                contentItem: Label {
                                                    text: parent.text
                                                    color: root.textStrong
                                                    horizontalAlignment: Text.AlignHCenter
                                                    verticalAlignment: Text.AlignVCenter
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Page {
                background: Rectangle { color: "transparent" }

                ScrollView {
                    anchors.fill: parent
                    clip: true

                    ColumnLayout {
                        width: Math.max(root.width - 40, 920)
                        spacing: 18

                        Rectangle {
                            Layout.fillWidth: true
                            radius: 22
                            color: root.cardBg
                            border.color: root.cardEdge
                            implicitHeight: 162

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 20
                                spacing: 18

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Label {
                                        text: "Match Dashboard"
                                        color: root.textStrong
                                        font.pixelSize: 24
                                        font.bold: true
                                    }

                                    Label {
                                        text: modeTitle(selectedGame) + " · Startscore " + selectedStartScore + " · " + players.count + " Spieler"
                                        color: root.textMuted
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }

                                ColumnLayout {
                                    spacing: 8

                                    Button {
                                        text: "Zurück zu Spielern"
                                        onClicked: backOneStep()
                                        background: Rectangle {
                                            radius: 16
                                            color: Qt.rgba(255, 255, 255, 0.08)
                                        }
                                        contentItem: Label {
                                            text: parent.text
                                            color: root.textStrong
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                            font.pixelSize: 14
                                            font.bold: true
                                        }
                                    }

                                    Button {
                                        text: "Match neu starten"
                                        onClicked: initializeMatch()
                                        background: Rectangle {
                                            radius: 16
                                            color: root.accentAlt
                                        }
                                        contentItem: Label {
                                            text: parent.text
                                            color: "#031219"
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                            font.pixelSize: 14
                                            font.bold: true
                                        }
                                    }
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            radius: 22
                            color: root.cardBg
                            border.color: root.cardEdge
                            implicitHeight: 190

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 14

                                RowLayout {
                                    Layout.fillWidth: true

                                    Label {
                                        text: "Aktiver Spieler"
                                        color: root.textStrong
                                        font.pixelSize: 20
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }

                                    Rectangle {
                                        width: 14
                                        height: 14
                                        radius: 7
                                        color: root.accentAlt
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    radius: 18
                                    color: Qt.rgba(255, 255, 255, 0.04)
                                    implicitHeight: 68

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 14

                                        Label {
                                            text: selectedPlayerName === "" ? "Kein Spieler ausgewählt" : selectedPlayerName
                                            color: root.textStrong
                                            font.pixelSize: 18
                                            font.bold: true
                                            Layout.fillWidth: true
                                        }

                                        Label {
                                            text: "Am Zug"
                                            color: root.accentAlt
                                            font.bold: true
                                        }
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10

                                    TextField {
                                        id: pointsField
                                        Layout.preferredWidth: 160
                                        placeholderText: "Punkte"
                                        inputMethodHints: Qt.ImhDigitsOnly
                                        validator: IntValidator { bottom: 1; top: 180 }
                                        onAccepted: applyPoints()
                                    }

                                    Button {
                                        text: "Eintragen"
                                        enabled: players.count > 0
                                        onClicked: applyPoints()
                                        background: Rectangle {
                                            radius: 16
                                            color: root.accent
                                        }
                                        contentItem: Label {
                                            text: parent.text
                                            color: "#031219"
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                            font.pixelSize: 14
                                            font.bold: true
                                        }
                                    }

                                    Button {
                                        text: "Nächster Spieler"
                                        enabled: players.count > 0
                                        onClicked: nextPlayer()
                                        background: Rectangle {
                                            radius: 16
                                            color: Qt.rgba(255, 255, 255, 0.08)
                                        }
                                        contentItem: Label {
                                            text: parent.text
                                            color: root.textStrong
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                            font.pixelSize: 14
                                            font.bold: true
                                        }
                                    }
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            radius: 22
                            color: root.cardBg
                            border.color: root.cardEdge
                            implicitHeight: 370

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 12

                                Label {
                                    text: "Scoreboard"
                                    color: root.textStrong
                                    font.pixelSize: 20
                                    font.bold: true
                                }

                                ListView {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    clip: true
                                    spacing: 10
                                    model: players

                                    delegate: Rectangle {
                                        width: ListView.view.width
                                        height: 64
                                        radius: 18
                                        color: name === selectedPlayerName ? Qt.rgba(24, 198, 181, 0.16) : Qt.rgba(255, 255, 255, 0.04)
                                        border.color: name === selectedPlayerName ? root.accent : Qt.rgba(255, 255, 255, 0.08)

                                        MouseArea {
                                            anchors.fill: parent
                                            onClicked: selectedPlayerName = name
                                        }

                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.margins: 14
                                            spacing: 12

                                            Rectangle {
                                                width: 36
                                                height: 36
                                                radius: 18
                                                color: name === selectedPlayerName ? root.accent : Qt.rgba(255, 255, 255, 0.12)

                                                Label {
                                                    anchors.centerIn: parent
                                                    text: name.length > 0 ? name.charAt(0).toUpperCase() : "?"
                                                    color: "#031219"
                                                    font.bold: true
                                                }
                                            }

                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 2

                                                Label {
                                                    text: name
                                                    color: root.textStrong
                                                    font.pixelSize: 16
                                                    font.bold: true
                                                }

                                                Label {
                                                    text: name === selectedPlayerName ? "Aktiv" : "Wartet"
                                                    color: root.textMuted
                                                }
                                            }

                                            Label {
                                                text: score + " Punkte"
                                                color: root.textStrong
                                                font.pixelSize: 16
                                                font.bold: true
                                            }

                                            Label {
                                                text: darts + " Darts"
                                                color: root.textMuted
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}