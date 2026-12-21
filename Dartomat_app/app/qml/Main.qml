import QtQuick
import QtQuick.Controls
import Dartomat

ApplicationWindow {
    id: mainWindow

    width: 1024
    height: 768
    minimumWidth: 340
    minimumHeight: 560
    visible: true
    title: qsTr("Dartomat")
    color: Theme.colors.background

    // The Basic style (set in main.cpp) draws every stock control from
    // this palette, so they follow the light/dark theme automatically.
    palette {
        window: Theme.colors.background
        windowText: Theme.colors.text
        base: Theme.colors.surface
        alternateBase: Theme.colors.surfaceAlt
        text: Theme.colors.text
        button: Theme.colors.surfaceAlt
        buttonText: Theme.colors.text
        highlight: Theme.colors.primary
        highlightedText: Theme.colors.primaryText
        placeholderText: Theme.colors.textMuted
        light: Theme.colors.surfaceAlt
        midlight: Theme.colors.surfaceAlt
        mid: Theme.colors.border
        dark: Theme.colors.textMuted
        shadow: "#000000"
        toolTipBase: Theme.colors.surfaceAlt
        toolTipText: Theme.colors.text
    }

    font.family: Theme.fonts.family
    font.pixelSize: Theme.fonts.sizeMedium

    App {
        id: app
        anchors.fill: parent
    }

    // On Android, back closes the window unless something takes it.
    onClosing: (close) => {
        if (Qt.platform.os === "android" && app.goBack())
            close.accepted = false
    }
}
