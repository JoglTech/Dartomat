pragma Singleton
import QtQuick
import Dartomat

QtObject {
    readonly property QtObject colors: Colors
    readonly property QtObject fonts: Fonts

    readonly property int spacing: 8
    readonly property int padding: 16
    readonly property int radius: 10
    // Minimum size for anything tappable (Apple HIG / Material: ~44-48 px).
    readonly property int touchTarget: 44

    // Width from which pages switch from a single stacked column (phones)
    // to side-by-side layouts (tablets, notebooks).
    readonly property int wideBreakpoint: 760

    // A 3-dart average, "–" before the first dart.
    function averageText(average, darts) {
        return darts > 0 ? average.toFixed(1) : "–"
    }

    // Short label for a dart, e.g. "T20", "D5", "7", "25", "BULL", "–".
    // `ring` is a GameController.Ring value.
    function dartLabel(sector, ring) {
        switch (ring) {
        case GameController.Ring.Miss: return "–"
        case GameController.Ring.Single: return String(sector)
        case GameController.Ring.Double: return "D" + sector
        case GameController.Ring.Treble: return "T" + sector
        case GameController.Ring.OuterBull: return "25"
        case GameController.Ring.InnerBull: return "BULL"
        }
        return "?"
    }

    function checkoutRuleName(rule) {
        switch (rule) {
        case GameController.CheckoutRule.StraightOut: return qsTr("Straight out")
        case GameController.CheckoutRule.DoubleOut: return qsTr("Double out")
        case GameController.CheckoutRule.MasterOut: return qsTr("Master out")
        }
        return ""
    }

    function checkInRuleName(rule) {
        switch (rule) {
        case GameController.CheckInRule.StraightIn: return qsTr("Straight in")
        case GameController.CheckInRule.DoubleIn: return qsTr("Double in")
        case GameController.CheckInRule.MasterIn: return qsTr("Master in")
        }
        return ""
    }

    // The games in the order they're offered.
    readonly property var gameTypes: [
        GameController.GameType.X01,
        GameController.GameType.Cricket,
        GameController.GameType.AroundTheClock,
        GameController.GameType.Shanghai,
        GameController.GameType.Elimination,
        GameController.GameType.Highscore,
        GameController.GameType.Killer,
        GameController.GameType.Splitscore,
        GameController.GameType.Bobs27,
        GameController.GameType.Checkout121
    ]

    function gameTypeName(type) {
        switch (type) {
        case GameController.GameType.X01: return qsTr("X01")
        case GameController.GameType.Cricket: return qsTr("Cricket")
        case GameController.GameType.AroundTheClock: return qsTr("Around the Clock")
        case GameController.GameType.Shanghai: return qsTr("Shanghai")
        case GameController.GameType.Elimination: return qsTr("Elimination")
        case GameController.GameType.Highscore: return qsTr("Highscore")
        case GameController.GameType.Killer: return qsTr("Killer")
        case GameController.GameType.Splitscore: return qsTr("Splitscore")
        case GameController.GameType.Bobs27: return qsTr("Bob's 27")
        case GameController.GameType.Checkout121: return qsTr("121 Checkout")
        }
        return ""
    }

    // The rules in two or three lines, for the new-game page.
    function gameRules(type) {
        switch (type) {
        case GameController.GameType.X01:
            return qsTr("Count down from the starting score to exactly 0. Going below 0 (or to 1 when a double is needed) is a bust: the turn doesn't count.")
        case GameController.GameType.Cricket:
            return qsTr("Close 15–20 and the bull with three marks each (double = 2, treble = 3). Hits on numbers you closed and an opponent hasn't score points. Close everything with the most points to win.")
        case GameController.GameType.AroundTheClock:
            return qsTr("Hit 1 to 20 in order, then the bull. The first to finish wins.")
        case GameController.GameType.Shanghai:
            return qsTr("Round 1 aims at the 1, round 2 at the 2, and so on; only that number scores. Single, double and treble of it in one turn (Shanghai) wins at once, otherwise the most points.")
        case GameController.GameType.Elimination:
            return qsTr("Count up to exactly the target. Land on an opponent's score and they go back to 0. Going over is a bust.")
        case GameController.GameType.Highscore:
            return qsTr("Score as many points as you can. The most points after the last round win.")
        case GameController.GameType.Killer:
            return qsTr("Everyone gets a number. Hit its double to become a killer, then hit the others' doubles to take their lives. Hitting your own double as a killer costs a life. The last one standing wins.")
        case GameController.GameType.Splitscore:
            return qsTr("Start with 40. Targets: 15, 16, any double, 17, 18, any treble, 19, 20, bull. Hits add their points; a turn without a hit halves your score.")
        case GameController.GameType.Bobs27:
            return qsTr("Training: doubles. Start with 27. Round 1 aims at D1, round 2 at D2 … then the bull. Each hit adds the double's points; a turn without a hit takes them away. At 0 or below you're out.")
        case GameController.GameType.Checkout121:
            return qsTr("Training: finishing. Check out 121 with 9 darts (3 turns), ending on a double. Made it: the next target is 122. Missed: one lower, but never below 121. The most checkouts win.")
        }
        return ""
    }

    function cricketModeName(mode) {
        switch (mode) {
        case GameController.CricketMode.Standard: return qsTr("Standard")
        case GameController.CricketMode.CutThroat: return qsTr("Cut-throat")
        case GameController.CricketMode.NoScore: return qsTr("No score")
        }
        return ""
    }

    function aroundTheClockModeName(mode) {
        switch (mode) {
        case GameController.AroundTheClockMode.Any: return qsTr("Any segment")
        case GameController.AroundTheClockMode.Fast: return qsTr("Fast (double 2, treble 3)")
        case GameController.AroundTheClockMode.Singles: return qsTr("Singles only")
        case GameController.AroundTheClockMode.Doubles: return qsTr("Doubles only")
        case GameController.AroundTheClockMode.Trebles: return qsTr("Trebles only")
        }
        return ""
    }

    // The options of a game that aren't set, as the game would use them.
    function defaultGameOptions(type) {
        const options = { legsToWinSet: 1, setsToWinMatch: 1 }
        switch (type) {
        case GameController.GameType.X01:
            options.startingScore = SettingsController.defaultStartingScore
            options.checkInRule = SettingsController.defaultCheckInRule
            options.checkoutRule = SettingsController.defaultCheckoutRule
            options.legsToWinSet = SettingsController.defaultLegsToWinSet
            options.setsToWinMatch = SettingsController.defaultSetsToWinMatch
            break
        case GameController.GameType.Cricket:
            options.cricketMode = GameController.CricketMode.Standard
            break
        case GameController.GameType.AroundTheClock:
            options.aroundTheClockMode = GameController.AroundTheClockMode.Any
            options.aroundTheClockBull = true
            break
        case GameController.GameType.Shanghai:
            options.rounds = 7
            break
        case GameController.GameType.Highscore:
            options.rounds = 10
            break
        case GameController.GameType.Checkout121:
            options.rounds = 30
            break
        case GameController.GameType.Elimination:
            options.targetScore = 301
            options.checkoutRule = GameController.CheckoutRule.StraightOut
            break
        case GameController.GameType.Killer:
            options.lives = 3
            break
        }
        return options
    }

    // One line about a match: "501 · Double out · First to 3 legs".
    function gameDescription(type, options) {
        const parts = []
        switch (type) {
        case GameController.GameType.X01:
            parts.push(options.startingScore)
            if (options.checkInRule !== GameController.CheckInRule.StraightIn)
                parts.push(checkInRuleName(options.checkInRule))
            parts.push(checkoutRuleName(options.checkoutRule))
            break
        case GameController.GameType.Cricket:
            parts.push(qsTr("Cricket"))
            if (options.cricketMode !== GameController.CricketMode.Standard)
                parts.push(cricketModeName(options.cricketMode))
            break
        case GameController.GameType.AroundTheClock:
            parts.push(qsTr("Around the Clock"))
            parts.push(aroundTheClockModeName(options.aroundTheClockMode))
            if (!options.aroundTheClockBull)
                parts.push(qsTr("no bull"))
            break
        case GameController.GameType.Shanghai:
        case GameController.GameType.Highscore:
            parts.push(gameTypeName(type))
            parts.push(qsTr("%1 rounds").arg(options.rounds > 0 ? options.rounds
                            : (type === GameController.GameType.Shanghai ? 7 : 10)))
            break
        case GameController.GameType.Elimination:
            parts.push(qsTr("Elimination %1").arg(options.targetScore))
            if (options.checkoutRule !== GameController.CheckoutRule.StraightOut)
                parts.push(checkoutRuleName(options.checkoutRule))
            break
        case GameController.GameType.Checkout121:
            parts.push(gameTypeName(type))
            parts.push(qsTr("%1 turns").arg(options.rounds > 0 ? options.rounds : 30))
            break
        case GameController.GameType.Killer:
            parts.push(qsTr("Killer"))
            parts.push(options.lives === 1 ? qsTr("1 life") : qsTr("%1 lives").arg(options.lives))
            break
        default:
            parts.push(gameTypeName(type))
        }
        if (options.legsToWinSet > 1 || options.setsToWinMatch > 1)
            parts.push(qsTr("First to %1 legs").arg(options.legsToWinSet))
        if (options.setsToWinMatch > 1)
            parts.push(qsTr("%1 sets").arg(options.setsToWinMatch))
        return parts.join(" · ")
    }
}
