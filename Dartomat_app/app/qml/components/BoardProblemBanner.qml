import QtQuick
import QtQuick.Controls
import Dartomat

// Tells what keeps the board from detecting darts, until that is solved.
Rectangle {
    id: root

    visible: DeviceController.boardProblem.length > 0
    implicitHeight: label.implicitHeight + 2 * Theme.spacing
    color: Theme.colors.danger

    Label {
        id: label
        anchors.fill: parent
        anchors.margins: Theme.spacing
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.WordWrap
        text: qsTr("Board: %1").arg(DeviceController.boardProblem)
        color: Theme.colors.dark ? "#14171c" : "#ffffff"
        font.bold: true
    }
}
