import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// A titled surface grouping related content. Children are laid out in a
// ColumnLayout below the title.
Rectangle {
    id: root

    property string title
    default property alias content: column.data

    implicitWidth: column.implicitWidth + 2 * Theme.padding
    implicitHeight: column.implicitHeight + 2 * Theme.padding
    color: Theme.colors.surface
    radius: Theme.radius
    border.color: Theme.colors.border
    border.width: 1

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: Theme.padding
        spacing: Theme.spacing

        Label {
            visible: root.title.length > 0
            text: root.title
            color: Theme.colors.textMuted
            font.pixelSize: Theme.fonts.sizeSmall
            font.bold: true
            font.capitalization: Font.AllUppercase
            font.letterSpacing: 0.8
        }
    }
}
