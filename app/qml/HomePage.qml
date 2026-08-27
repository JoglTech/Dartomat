import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    spacing: 24
    
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 200
        radius: 24
        color: "#0e1d25"
        border.color: "#20333d"
        
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 24
            spacing: 16
            
            Label {
                text: "Dartomat"
                color: "#eef7f8"
                font.pixelSize: 34
                font.bold: true
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
            }
            
            Label {
                text: "Smart Dart Scoring System"
                color: "#94a3ad"
                font.pixelSize: 16
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
            }
        }
    }
    
    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 16
        rowSpacing: 16
        
        Button {
            text: "New Game"
            Layout.fillWidth: true
            onClicked: console.log("New Game clicked")
            background: Rectangle { radius: 12; color: "#18c6b5" }
            contentItem: Label {
                text: parent.text
                color: "#04131b"
                font.bold: true
                font.pixelSize: 16
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
        }
        
        Button {
            text: "Players"
            Layout.fillWidth: true
            onClicked: console.log("Players clicked")
            background: Rectangle { radius: 12; color: "#0e1d25"; border.color: "#20333d" }
            contentItem: Label {
                text: parent.text
                color: "#eef7f8"
                font.bold: true
                font.pixelSize: 16
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
        }
        
        Button {
            text: "Statistics"
            Layout.fillWidth: true
            onClicked: console.log("Statistics clicked")
            background: Rectangle { radius: 12; color: "#0e1d25"; border.color: "#20333d" }
            contentItem: Label {
                text: parent.text
                color: "#eef7f8"
                font.bold: true
                font.pixelSize: 16
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
        }
        
        Button {
            text: "Settings"
            Layout.fillWidth: true
            onClicked: console.log("Settings clicked")
            background: Rectangle { radius: 12; color: "#0e1d25"; border.color: "#20333d" }
            contentItem: Label {
                text: parent.text
                color: "#eef7f8"
                font.bold: true
                font.pixelSize: 16
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
        }
    }
}
