import QtQuick
import QtQuick.Controls
import Dartomat

// Board connection status: a colored dot, plus a label unless `compact`.
// Clicking it emits clicked() (pages use that to open the device settings).
AbstractButton {
    id: root

    property bool compact: false

    readonly property int connectionState: DeviceController.connectionState
    readonly property color stateColor: {
        switch (connectionState) {
        case DeviceController.ConnectionState.Connected: return Theme.colors.success
        case DeviceController.ConnectionState.Connecting: return Theme.colors.warning
        default: return Theme.colors.textMuted
        }
    }
    readonly property string stateText: {
        switch (connectionState) {
        case DeviceController.ConnectionState.Connected: {
            const name = DeviceController.deviceName.length > 0 ? DeviceController.deviceName : qsTr("Board connected")
            return DeviceController.batteryPercent >= 0 ? qsTr("%1 · %2%").arg(name).arg(DeviceController.batteryPercent) : name
        }
        case DeviceController.ConnectionState.Connecting: return qsTr("Connecting…")
        default: return qsTr("No board")
        }
    }

    implicitHeight: Theme.touchTarget
    implicitWidth: row.implicitWidth + 2 * Theme.spacing
    hoverEnabled: true
    Accessible.name: stateText
    ToolTip.visible: compact && hovered
    ToolTip.text: stateText

    background: Rectangle {
        radius: Theme.radius
        color: root.down || root.hovered ? Theme.colors.surfaceAlt : "transparent"
    }

    contentItem: Item {
        Row {
            id: row
            anchors.centerIn: parent
            spacing: Theme.spacing

            Rectangle {
                id: dot
                anchors.verticalCenter: parent.verticalCenter
                width: 12
                height: 12
                radius: 6
                color: root.stateColor

                SequentialAnimation on opacity {
                    running: root.connectionState === DeviceController.ConnectionState.Connecting
                    loops: Animation.Infinite
                    alwaysRunToEnd: true
                    NumberAnimation { to: 0.25; duration: 600 }
                    NumberAnimation { to: 1.0; duration: 600 }
                }
            }

            Label {
                visible: !root.compact
                anchors.verticalCenter: parent.verticalCenter
                text: root.stateText
                color: Theme.colors.text
                font.pixelSize: Theme.fonts.sizeSmall
            }
        }
    }
}
