import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// Navigation between all pages. Pages only emit intent signals; which page
// follows which is decided here, in one place.
Item {
    id: root

    // Android's back button/gesture: does what the page's own back arrow
    // does. False on the home page, where back leaves the app.
    function goBack() {
        if (stack.depth <= 1)
            return false
        stack.currentItem.backClicked()
        return true
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Stays on every page for as long as the board can't detect darts.
        BoardProblemBanner {
            Layout.fillWidth: true
        }
        StackView {
            id: stack
            Layout.fillWidth: true
            Layout.fillHeight: true
            initialItem: homePage
        }
    }

    Component {
        id: homePage
        HomePage {
            onNewGameClicked: stack.push(playersPage)
            onResumeGameClicked: stack.push(gamePage)
            onStatisticsClicked: stack.push(statisticsPage)
            onSettingsClicked: stack.push(settingsPage)
        }
    }

    Component {
        id: playersPage
        PlayersPage {
            onBackClicked: stack.pop()
            // Replace, so "back" from the game returns home, not to setup.
            onGameStarted: stack.replace(gamePage)
            onSettingsClicked: stack.push(settingsPage)
        }
    }

    Component {
        id: gamePage
        GamePage {
            onBackClicked: stack.popToIndex(0)
            onSettingsClicked: stack.push(settingsPage)
        }
    }

    Component {
        id: statisticsPage
        StatisticsPage {
            onBackClicked: stack.pop()
        }
    }

    Component {
        id: settingsPage
        SettingsPage {
            onBackClicked: stack.pop()
        }
    }
}
