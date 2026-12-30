import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// How often each number was hit: a bar per number 1-20, the bull and misses.
ColumnLayout {
    id: root

    // 22 counts: the numbers 1-20, the bull, misses.
    property var counts: []

    readonly property int most: counts.length > 0 ? Math.max(1, Math.max.apply(null, counts)) : 1
    readonly property int total: {
        let sum = 0
        for (const count of counts)
            sum += count
        return sum
    }
    readonly property int favourite: {
        let best = -1
        for (let i = 0; i < Math.min(21, counts.length); ++i) {
            if (counts[i] > 0 && (best < 0 || counts[i] > counts[best]))
                best = i
        }
        return best
    }

    function name(index) {
        return index < 20 ? String(index + 1) : index === 20 ? qsTr("B") : qsTr("M")
    }

    spacing: 2

    RowLayout {
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            text: qsTr("Darts by number")
            color: Theme.colors.textMuted
            font.pixelSize: Theme.fonts.sizeSmall
            elide: Text.ElideRight
        }
        Label {
            visible: root.favourite >= 0
            text: root.favourite >= 0
                ? qsTr("most: %1 (%2%)").arg(root.favourite === 20 ? qsTr("Bull") : root.favourite + 1)
                    .arg((100 * root.counts[root.favourite] / Math.max(1, root.total)).toFixed(0))
                : ""
            color: Theme.colors.primary
            font.pixelSize: Theme.fonts.sizeSmall
            font.bold: true
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.preferredHeight: 72
        spacing: 2
        Repeater {
            model: root.counts
            Item {
                required property int index
                required property var modelData
                Layout.fillWidth: true
                Layout.fillHeight: true
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: Math.max(parent.modelData > 0 ? 2 : 1, parent.height * parent.modelData / root.most)
                    radius: 1
                    color: parent.index === 21 ? Theme.colors.textMuted
                        : parent.index === root.favourite ? Theme.colors.primary
                        : Qt.lighter(Theme.colors.primary, 1.6)
                    opacity: parent.modelData > 0 ? 1 : 0.4
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 2
        Repeater {
            model: root.counts.length
            Label {
                required property int index
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                horizontalAlignment: Text.AlignHCenter
                text: root.name(index)
                color: Theme.colors.textMuted
                font.pixelSize: 9
                // Only every other number fits on a phone.
                opacity: root.width >= 380 || index % 2 === 0 || index >= 19 ? 1 : 0
            }
        }
    }
}
