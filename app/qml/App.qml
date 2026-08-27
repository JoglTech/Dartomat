import QtQuick
import QtQuick.Controls
import Dartomat

Item {
    id: root

    StackView {
        id: stackView
        anchors.fill: parent
        initialItem: HomePage {}
    }
}
