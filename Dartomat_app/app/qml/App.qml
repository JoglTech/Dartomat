import QtQuick
import QtQuick.Controls
import Dartomat

// Navigation between all pages. Pages only emit intent signals; which page
// follows which is decided here, in one place.
Item {
    id: root

    StackView {
        id: stack
        anchors.fill: parent
        initialItem: homePage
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
