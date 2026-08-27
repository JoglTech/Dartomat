import QtQuick
import QtQuick.Controls
import Dartomat

Page {
    id: root

    background: Rectangle {
        color: Theme.colors.background
    }

    Label {
        anchors.centerIn: parent
        text: qsTr("Settings")
        color: Theme.colors.text
        font.family: Theme.fonts.family
        font.pixelSize: Theme.fonts.sizeLarge
    }
}
