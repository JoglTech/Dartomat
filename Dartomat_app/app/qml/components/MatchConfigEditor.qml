import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// Edits a match configuration. Stateless: the values come in through the
// properties and user changes go out through the *Edited signals, so the
// owner decides where they're stored (page state or SettingsController).
GridLayout {
    id: root

    property int startingScore: 501
    property int checkoutRule: GameController.CheckoutRule.DoubleOut
    property int legsToWinSet: 3
    property int setsToWinMatch: 1

    signal startingScoreEdited(int value)
    signal checkoutRuleEdited(int value)
    signal legsToWinSetEdited(int value)
    signal setsToWinMatchEdited(int value)

    readonly property var scorePresets: [101, 170, 301, 501, 701, 901, 1001]
    readonly property var checkoutRules: [
        { text: Theme.checkoutRuleName(GameController.CheckoutRule.DoubleOut), value: GameController.CheckoutRule.DoubleOut },
        { text: Theme.checkoutRuleName(GameController.CheckoutRule.StraightOut), value: GameController.CheckoutRule.StraightOut },
        { text: Theme.checkoutRuleName(GameController.CheckoutRule.MasterOut), value: GameController.CheckoutRule.MasterOut }
    ]

    columns: 2
    columnSpacing: Theme.padding
    rowSpacing: Theme.spacing

    Label { text: qsTr("Starting score"); color: Theme.colors.text }
    ComboBox {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        model: root.scorePresets
        currentIndex: root.scorePresets.indexOf(root.startingScore)
        onActivated: (index) => root.startingScoreEdited(root.scorePresets[index])
    }

    Label { text: qsTr("Checkout"); color: Theme.colors.text }
    ComboBox {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        model: root.checkoutRules
        textRole: "text"
        valueRole: "value"
        // Looked up in the JS model directly: indexOfValue() runs before
        // the model is populated and would stay at -1.
        currentIndex: root.checkoutRules.findIndex((rule) => rule.value === root.checkoutRule)
        onActivated: root.checkoutRuleEdited(currentValue)
    }

    Label { text: qsTr("Legs per set"); color: Theme.colors.text }
    SpinBox {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        from: 1
        to: 21
        value: root.legsToWinSet
        textFromValue: (value) => qsTr("First to %1").arg(value)
        onValueModified: root.legsToWinSetEdited(value)
    }

    Label { text: qsTr("Sets per match"); color: Theme.colors.text }
    SpinBox {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.touchTarget
        from: 1
        to: 13
        value: root.setsToWinMatch
        textFromValue: (value) => qsTr("First to %1").arg(value)
        onValueModified: root.setsToWinMatchEdited(value)
    }
}
