import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// The darts of the current turn, large enough to be read from the oche:
// three tiles with the field and its points, then the turn total (or what
// the game says instead: the target, BUST, HALVED, SHANGHAI!...).
Item {
    id: root

    // [{ sector, ring, points, uncertain }] -- at most 3; uncertain: the
    // board wasn't sure (may be the neighbouring field)
    property var darts: []
    property bool compact: false
    // The turn is over (3 darts or bust) and waits for "Next".
    property bool turnComplete: false
    property bool bust: false
    // This turn won the leg (a checkout in X01): the total glows green.
    property bool checkout: false
    // A remark on the turn from the game; shown instead of the total.
    property string note: ""
    // Shown instead of the total when set (e.g. the target), with its label.
    property string summaryValue: ""
    property string summaryLabel: qsTr("Turn")
    // The darts can be tapped to correct them.
    property bool editable: false

    signal dartClicked(int index)

    readonly property int turnTotal: {
        let total = 0
        for (const dart of darts)
            total += dart.points
        return total
    }
    readonly property real labelSize: Math.max(22, Math.min(height * 0.42, 72))

    implicitHeight: compact ? 72 : 150

    RowLayout {
        anchors.fill: parent
        spacing: root.compact ? 6 : Theme.spacing

        Repeater {
            model: 3
            Rectangle {
                id: tile
                required property int index
                readonly property var dart: index < root.darts.length ? root.darts[index] : null
                // The tile the next dart goes into.
                readonly property bool next: !root.turnComplete && index === root.darts.length
                readonly property bool uncertain: dart !== null && dart.uncertain === true

                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                radius: Theme.radius
                color: dart ? Theme.colors.surfaceAlt : Theme.colors.surface
                border.width: next || uncertain ? 2 : 1
                border.color: uncertain ? Theme.colors.warning : next ? Theme.colors.primary : Theme.colors.border

                // Tap a dart to correct it.
                TapHandler {
                    enabled: root.editable && tile.dart !== null
                    onTapped: root.dartClicked(tile.index)
                }
                HoverHandler {
                    enabled: root.editable && tile.dart !== null
                    cursorShape: Qt.PointingHandCursor
                }
                Label {
                    anchors.top: parent.top
                    anchors.right: parent.right
                    anchors.margins: 6
                    visible: root.editable && tile.dart !== null
                    text: "\u270E"
                    color: Theme.colors.textMuted
                    font.pixelSize: root.compact ? 11 : Theme.fonts.sizeSmall
                    Accessible.ignored: true
                }

                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 0
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: tile.dart ? Theme.dartLabel(tile.dart.sector, tile.dart.ring) : ""
                        color: Theme.colors.text
                        font.pixelSize: root.labelSize
                        font.bold: true
                    }
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        visible: tile.dart !== null && !root.compact
                        text: tile.dart ? tile.dart.points : ""
                        color: Theme.colors.textMuted
                        font.pixelSize: Theme.fonts.sizeMedium
                        font.features: { "tnum": 1 }
                    }
                }
                // The board wasn't sure: stays until the dart is corrected
                // or the turn ends.
                Label {
                    anchors.bottom: parent.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottomMargin: root.compact ? 2 : 6
                    visible: tile.uncertain
                    text: root.compact ? qsTr("unsure?") : qsTr("unsure – check?")
                    color: Theme.colors.warning
                    font.pixelSize: root.compact ? 10 : Theme.fonts.sizeSmall
                    font.bold: true
                }
            }
        }

        // Turn total, and what happens next.
        Rectangle {
            id: summaryTile
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 1
            radius: Theme.radius
            readonly property bool noted: root.bust || root.checkout || root.note !== ""
            // A checkout in the 121 practice doesn't end the leg: only its note.
            color: root.checkout || root.note === "CHECKOUT" ? Qt.darker(Theme.colors.success, 1.45)
                : root.bust || root.note === "HALVED" || root.note === "OUT" || root.note === "MISSED"
                    ? Qt.darker(Theme.colors.warning, 1.6)
                : root.note !== "" ? Qt.darker(Theme.colors.primary, 1.5) : Theme.colors.surface
            border.width: root.turnComplete || root.checkout ? 2 : 1
            border.color: root.checkout ? Theme.colors.success
                : root.bust ? Theme.colors.warning
                : root.turnComplete ? Theme.colors.primary : Theme.colors.border

            GlowFrame {
                active: root.checkout
                color: Theme.colors.success
                spread: 6
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 4
                spacing: 0
                Item { Layout.fillHeight: true }
                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: root.checkout ? qsTr("CHECKOUT")
                        : root.bust ? qsTr("BUST")
                        : root.note !== "" ? root.note
                        : root.summaryValue !== "" ? root.summaryValue : root.turnTotal
                    color: summaryTile.noted ? "#ffffff" : Theme.colors.text
                    font.pixelSize: root.labelSize
                    font.bold: true
                    font.features: { "tnum": 1 }
                    // Long notes ("Alice back to 0") shrink to fit.
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 12
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: root.checkout ? qsTr("%1 points").arg(root.turnTotal)
                        : root.turnComplete ? qsTr("press Next")
                        : root.note !== "" || root.summaryValue === "" ? qsTr("Turn") : root.summaryLabel
                    color: summaryTile.noted ? "#ffffff" : root.turnComplete ? Theme.colors.text : Theme.colors.textMuted
                    font.pixelSize: root.compact ? Theme.fonts.sizeSmall : Theme.fonts.sizeMedium
                    font.bold: root.turnComplete
                }
                Item { Layout.fillHeight: true }
            }
        }
    }
}
