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
}
