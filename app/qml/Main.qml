import QtQuick
import QtQuick.Window
import Dartomat

Window {
    id: mainWindow

    width: 1024
    height: 768
    visible: true
    title: qsTr("Dartomat")

    App {
        anchors.fill: parent
    }
}
