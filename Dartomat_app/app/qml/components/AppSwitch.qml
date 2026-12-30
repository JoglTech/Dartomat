import QtQuick
import QtQuick.Controls
import Dartomat

// Themed switch with a wrapping label. The Basic style's own switch
// doesn't read well on the dark palette.
Switch {
    id: control

    property color textColor: Theme.colors.text

    indicator: Rectangle {
        x: control.leftPadding
        anchors.verticalCenter: parent.verticalCenter
        implicitWidth: 44
        implicitHeight: 26
        radius: 13
        color: control.checked ? Theme.colors.primary : Theme.colors.surfaceAlt
        border.color: control.checked ? Theme.colors.primary : Theme.colors.border

        Rectangle {
            x: control.checked ? parent.width - width - 3 : 3
            anchors.verticalCenter: parent.verticalCenter
            width: 20
            height: 20
            radius: 10
            color: "#ffffff"
            Behavior on x { NumberAnimation { duration: 120 } }
        }
    }

    contentItem: Label {
        leftPadding: control.indicator.width + control.spacing
        text: control.text
        color: control.textColor
        wrapMode: Text.WordWrap
        verticalAlignment: Text.AlignVCenter
    }
}
