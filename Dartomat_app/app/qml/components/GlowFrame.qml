import QtQuick
import Dartomat

// A soft, pulsing glow around its parent while `active` (the green light of a
// checkout). Layered rounded frames just outside the parent's edge, no
// graphical effects module needed.
Item {
    id: root

    property bool active: false
    property color color: Theme.colors.success
    property real radius: Theme.radius
    property int spread: 10

    anchors.fill: parent
    anchors.margins: -spread
    visible: active
    z: -1

    Repeater {
        model: 4
        Rectangle {
            required property int index
            anchors.fill: parent
            anchors.margins: root.spread * index / 4
            radius: root.radius + root.spread * (4 - index) / 4
            color: "transparent"
            border.width: root.spread / 4 + 1
            border.color: root.color
            opacity: 0.1 + 0.12 * index
        }
    }

    SequentialAnimation on opacity {
        running: root.active
        loops: Animation.Infinite
        NumberAnimation { from: 0.45; to: 1.0; duration: 700; easing.type: Easing.InOutSine }
        NumberAnimation { from: 1.0; to: 0.45; duration: 700; easing.type: Easing.InOutSine }
    }
}
