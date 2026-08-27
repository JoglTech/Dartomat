import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat.theme

ApplicationWindow {
    id: root
    width: 1280
    height: 860
    visible: true
    title: "Dartomat"
    
    property int currentPageIndex: 0
    
    readonly property var pages: [
        { name: "Home", component: homePage },
        { name: "Game", component: gamePage },
        { name: "Players", component: playersPage },
        { name: "Statistics", component: statisticsPage },
        { name: "Settings", component: settingsPage }
    ]
    
    background: Rectangle {
        gradient: Gradient {
            GradientStop { position: 0.0; color: colors.bgTop }
            GradientStop { position: 1.0; color: colors.bgBottom }
        }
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
                color: theme.primaryColor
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
                Label { text: "Dartomat"; color: colors.textStrong; font.pixelSize: 22; font.bold: true }
                Label { text: pages[currentPageIndex].name; color: colors.textMuted }
            }
            
            RowLayout {
                spacing: 8
                Repeater {
                    model: pages.length
                    delegate: Rectangle {
                        width: 88
                        height: 30
                        radius: 15
                        color: index === currentPageIndex ? theme.primaryColor : Qt.rgba(255, 255, 255, 0.07)
                        border.color: index === currentPageIndex ? theme.primaryColor : Qt.rgba(255, 255, 255, 0.10)
                        Label {
                            anchors.centerIn: parent
                            text: pages[index].name
                            color: index === currentPageIndex ? "#04131b" : colors.textMuted
                            font.pixelSize: 13
                            font.bold: true
                        }
                        MouseArea { anchors.fill: parent; onClicked: currentPageIndex = index }
                    }
                }
            }
        }
    }
    
    StackLayout {
        anchors.fill: parent
        anchors.margins: 20
        currentIndex: currentPageIndex
        Component { id: homePage; HomePage {} }
        Component { id: gamePage; GamePage {} }
        Component { id: playersPage; PlayersPage {} }
        Component { id: statisticsPage; StatisticsPage {} }
        Component { id: settingsPage; SettingsPage {} }
    }
}
