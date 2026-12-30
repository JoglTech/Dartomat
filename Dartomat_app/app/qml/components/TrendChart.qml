import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// A small line chart of one figure over the last games, oldest left.
ColumnLayout {
    id: root

    property var values: []
    property string label: ""
    property bool percent: false

    readonly property real minimum: values.length > 0 ? Math.min.apply(null, values) : 0
    readonly property real maximum: values.length > 0 ? Math.max.apply(null, values) : 0

    function format(value) {
        return percent ? qsTr("%1%").arg(value.toFixed(0)) : value.toFixed(1)
    }

    spacing: 2

    RowLayout {
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            text: qsTr("%1 · last %n game(s)", "", root.values.length).arg(root.label)
            color: Theme.colors.textMuted
            font.pixelSize: Theme.fonts.sizeSmall
            elide: Text.ElideRight
        }
        Label {
            visible: root.values.length > 0
            text: root.values.length > 0 ? root.format(root.values[root.values.length - 1]) : ""
            color: Theme.colors.primary
            font.pixelSize: Theme.fonts.sizeSmall
            font.bold: true
        }
    }

    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: 72

        Label {
            anchors.centerIn: parent
            visible: root.values.length < 2
            text: qsTr("A chart after two games")
            color: Theme.colors.textMuted
            font.pixelSize: Theme.fonts.sizeSmall
        }

        Canvas {
            id: canvas
            anchors.fill: parent
            visible: root.values.length >= 2

            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onVisibleChanged: requestPaint()
            Connections {
                target: root
                function onValuesChanged() { canvas.requestPaint() }
            }
            Connections {
                target: Theme.colors
                function onPrimaryChanged() { canvas.requestPaint() }
            }

            onPaint: {
                const context = getContext("2d")
                context.reset()
                const count = root.values.length
                if (count < 2 || width <= 0 || height <= 0)
                    return
                const margin = 4
                const span = root.maximum - root.minimum
                const x = (index) => margin + index * (width - 2 * margin) / (count - 1)
                // A flat line in the middle if all games were equal.
                const y = (value) => span > 0
                    ? height - margin - (value - root.minimum) / span * (height - 2 * margin)
                    : height / 2

                context.strokeStyle = Theme.colors.border
                context.lineWidth = 1
                context.beginPath()
                context.moveTo(0, height - 0.5)
                context.lineTo(width, height - 0.5)
                context.stroke()

                context.strokeStyle = Theme.colors.primary
                context.lineWidth = 2
                context.lineJoin = "round"
                context.beginPath()
                for (let i = 0; i < count; ++i) {
                    if (i === 0)
                        context.moveTo(x(i), y(root.values[i]))
                    else
                        context.lineTo(x(i), y(root.values[i]))
                }
                context.stroke()

                context.fillStyle = Theme.colors.primary
                for (let i = 0; i < count; ++i) {
                    context.beginPath()
                    context.arc(x(i), y(root.values[i]), i === count - 1 ? 3.5 : 2, 0, 2 * Math.PI)
                    context.fill()
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        visible: root.values.length >= 2
        Label {
            Layout.fillWidth: true
            text: qsTr("low %1").arg(root.format(root.minimum))
            color: Theme.colors.textMuted
            font.pixelSize: Theme.fonts.sizeSmall
        }
        Label {
            text: qsTr("high %1").arg(root.format(root.maximum))
            color: Theme.colors.textMuted
            font.pixelSize: Theme.fonts.sizeSmall
        }
    }
}
