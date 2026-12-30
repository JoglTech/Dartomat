import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// Edits the options of one game (and the legs/sets of the match).
// Stateless: the values come in through `options` and every change goes
// out as a whole new map through optionsEdited(), so the owner decides
// where it's kept (page state or SettingsController).
GridLayout {
    id: root

    property int gameType: GameController.GameType.X01
    // { startingScore, checkInRule, checkoutRule, cricketMode, ... }
    property var options: Theme.defaultGameOptions(gameType)
    // Show the legs/sets rows.
    property bool showMatchFormat: true

    signal optionsEdited(var options)

    function set(key, value) {
        const changed = Object.assign({}, options)
        changed[key] = value
        optionsEdited(changed)
    }

    readonly property bool isX01: gameType === GameController.GameType.X01
    readonly property var scorePresets: [101, 170, 301, 501, 701, 901, 1001]
    readonly property bool customScore: scorePresets.indexOf(options.startingScore) < 0
    readonly property var checkInRules: [
        { text: Theme.checkInRuleName(GameController.CheckInRule.StraightIn), value: GameController.CheckInRule.StraightIn },
        { text: Theme.checkInRuleName(GameController.CheckInRule.DoubleIn), value: GameController.CheckInRule.DoubleIn },
        { text: Theme.checkInRuleName(GameController.CheckInRule.MasterIn), value: GameController.CheckInRule.MasterIn }
    ]
    readonly property var checkoutRules: [
        { text: Theme.checkoutRuleName(GameController.CheckoutRule.StraightOut), value: GameController.CheckoutRule.StraightOut },
        { text: Theme.checkoutRuleName(GameController.CheckoutRule.DoubleOut), value: GameController.CheckoutRule.DoubleOut },
        { text: Theme.checkoutRuleName(GameController.CheckoutRule.MasterOut), value: GameController.CheckoutRule.MasterOut }
    ]
    readonly property var cricketModes: [
        { text: Theme.cricketModeName(GameController.CricketMode.Standard), value: GameController.CricketMode.Standard },
        { text: Theme.cricketModeName(GameController.CricketMode.CutThroat), value: GameController.CricketMode.CutThroat },
        { text: Theme.cricketModeName(GameController.CricketMode.NoScore), value: GameController.CricketMode.NoScore }
    ]
    readonly property var clockModes: [
        GameController.AroundTheClockMode.Any, GameController.AroundTheClockMode.Fast,
        GameController.AroundTheClockMode.Singles, GameController.AroundTheClockMode.Doubles,
        GameController.AroundTheClockMode.Trebles
    ].map((mode) => ({ text: Theme.aroundTheClockModeName(mode), value: mode }))
    readonly property var targetPresets: [101, 201, 301, 401, 501]

    columns: 2
    columnSpacing: Theme.padding
    rowSpacing: Theme.spacing

    // --- X01 ---------------------------------------------------------------
    Label { visible: root.isX01; text: qsTr("Starting score"); color: Theme.colors.text }
    ComboBox {
        visible: root.isX01
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        model: root.scorePresets.map(String).concat([qsTr("Custom")])
        currentIndex: root.customScore ? root.scorePresets.length : root.scorePresets.indexOf(root.options.startingScore)
        onActivated: (index) => {
            if (index < root.scorePresets.length)
                root.set("startingScore", root.scorePresets[index])
            else if (!root.customScore)
                root.set("startingScore", 401) // any value that isn't a preset; edited below
        }
    }

    Label { visible: root.isX01 && root.customScore; text: qsTr("Custom score"); color: Theme.colors.text }
    SpinBox {
        visible: root.isX01 && root.customScore
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        from: 2
        to: 9999
        stepSize: 50
        editable: true
        value: root.options.startingScore || 501
        onValueModified: root.set("startingScore", value)
    }

    Label { visible: root.isX01; text: qsTr("Check-in"); color: Theme.colors.text }
    ComboBox {
        visible: root.isX01
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        model: root.checkInRules
        textRole: "text"
        valueRole: "value"
        currentIndex: root.checkInRules.findIndex((rule) => rule.value === root.options.checkInRule)
        onActivated: root.set("checkInRule", currentValue)
    }

    // --- Elimination ---------------------------------------------------------
    Label { visible: root.gameType === GameController.GameType.Elimination; text: qsTr("Target score"); color: Theme.colors.text }
    ComboBox {
        visible: root.gameType === GameController.GameType.Elimination
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        model: root.targetPresets
        currentIndex: Math.max(0, root.targetPresets.indexOf(root.options.targetScore))
        onActivated: (index) => root.set("targetScore", root.targetPresets[index])
    }

    // --- X01 and Elimination: checkout ------------------------------------------
    Label {
        visible: root.isX01 || root.gameType === GameController.GameType.Elimination
        text: qsTr("Checkout")
        color: Theme.colors.text
    }
    ComboBox {
        visible: root.isX01 || root.gameType === GameController.GameType.Elimination
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        model: root.checkoutRules
        textRole: "text"
        valueRole: "value"
        // Looked up in the JS model directly: indexOfValue() runs before
        // the model is populated and would stay at -1.
        currentIndex: root.checkoutRules.findIndex((rule) => rule.value === root.options.checkoutRule)
        onActivated: root.set("checkoutRule", currentValue)
    }

    // --- Cricket -------------------------------------------------------------
    Label { visible: root.gameType === GameController.GameType.Cricket; text: qsTr("Mode"); color: Theme.colors.text }
    ComboBox {
        visible: root.gameType === GameController.GameType.Cricket
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        model: root.cricketModes
        textRole: "text"
        valueRole: "value"
        currentIndex: root.cricketModes.findIndex((mode) => mode.value === root.options.cricketMode)
        onActivated: root.set("cricketMode", currentValue)
    }

    // --- Around the Clock ------------------------------------------------------
    Label { visible: root.gameType === GameController.GameType.AroundTheClock; text: qsTr("Counts"); color: Theme.colors.text }
    ComboBox {
        visible: root.gameType === GameController.GameType.AroundTheClock
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        model: root.clockModes
        textRole: "text"
        valueRole: "value"
        currentIndex: root.clockModes.findIndex((mode) => mode.value === root.options.aroundTheClockMode)
        onActivated: root.set("aroundTheClockMode", currentValue)
    }
    AppSwitch {
        visible: root.gameType === GameController.GameType.AroundTheClock
        Layout.columnSpan: 2
        Layout.fillWidth: true
        text: qsTr("Finish on the bull")
        checked: root.options.aroundTheClockBull !== false
        onToggled: root.set("aroundTheClockBull", checked)
    }

    // --- Shanghai, Highscore -----------------------------------------------------
    Label {
        visible: root.gameType === GameController.GameType.Shanghai || root.gameType === GameController.GameType.Highscore
        text: qsTr("Rounds")
        color: Theme.colors.text
    }
    SpinBox {
        visible: root.gameType === GameController.GameType.Shanghai || root.gameType === GameController.GameType.Highscore
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        from: 1
        // Highscore: 33 rounds are the 99-dart scoring practice.
        to: root.gameType === GameController.GameType.Shanghai ? 20 : 33
        value: root.options.rounds || (root.gameType === GameController.GameType.Shanghai ? 7 : 10)
        onValueModified: root.set("rounds", value)
    }

    // --- 121 Checkout ------------------------------------------------------------
    Label {
        visible: root.gameType === GameController.GameType.Checkout121
        text: qsTr("Turns (3 per try)")
        color: Theme.colors.text
    }
    SpinBox {
        visible: root.gameType === GameController.GameType.Checkout121
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        from: 3
        to: 99
        stepSize: 3
        value: root.options.rounds || 30
        onValueModified: root.set("rounds", value)
    }

    // --- Killer --------------------------------------------------------------
    Label { visible: root.gameType === GameController.GameType.Killer; text: qsTr("Lives"); color: Theme.colors.text }
    SpinBox {
        visible: root.gameType === GameController.GameType.Killer
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        from: 1
        to: 9
        value: root.options.lives || 3
        onValueModified: root.set("lives", value)
    }

    // --- Match format ----------------------------------------------------------
    Label { visible: root.showMatchFormat; text: qsTr("Legs per set"); color: Theme.colors.text }
    SpinBox {
        visible: root.showMatchFormat
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        from: 1
        to: 21
        value: root.options.legsToWinSet || 1
        textFromValue: (value) => qsTr("First to %1").arg(value)
        onValueModified: root.set("legsToWinSet", value)
    }

    Label { visible: root.showMatchFormat; text: qsTr("Sets per match"); color: Theme.colors.text }
    SpinBox {
        visible: root.showMatchFormat
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        from: 1
        to: 13
        value: root.options.setsToWinMatch || 1
        textFromValue: (value) => qsTr("First to %1").arg(value)
        onValueModified: root.set("setsToWinMatch", value)
    }
}
