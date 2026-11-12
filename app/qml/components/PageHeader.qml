import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

// Top bar for every page: optional back button, title (+ subtitle) and a
// slot on the right for page-specific actions.
Rectangle {
    id: root

    property string title
    property string subtitle
    property bool showBack: true
    default property alias actions: actionsRow.data

    signal backClicked()

    implicitHeight: 56
    color: Theme.colors.surface

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: Theme.colors.border
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: root.showBack ? 4 : Theme.padding
        anchors.rightMargin: Theme.spacing
        spacing: Theme.spacing

        AppButton {
            visible: root.showBack
            kind: AppButton.Flat
            text: "‹"
            font.pixelSize: Theme.fonts.sizeXLarge
            Accessible.name: qsTr("Back")
            onClicked: root.backClicked()
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            Label {
                Layout.fillWidth: true
                text: root.title
                color: Theme.colors.text
                font.pixelSize: Theme.fonts.sizeLarge
                font.bold: true
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                visible: root.subtitle.length > 0
                text: root.subtitle
                color: Theme.colors.textMuted
                font.pixelSize: Theme.fonts.sizeSmall
                elide: Text.ElideRight
            }
        }

        Row {
            id: actionsRow
            Layout.alignment: Qt.AlignVCenter
            spacing: Theme.spacing
        }
    }
}
