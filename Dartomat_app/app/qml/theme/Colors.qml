pragma Singleton
import QtQuick
import Dartomat

// Light and dark palettes. Which one is active follows
// SettingsController.theme; "System" follows the OS appearance.
QtObject {
    id: colors

    readonly property bool dark: {
        switch (SettingsController.theme) {
        case SettingsController.Theme.Dark:
            return true
        case SettingsController.Theme.Light:
            return false
        default:
            return Application.styleHints.colorScheme === Qt.ColorScheme.Dark
        }
    }

    readonly property color background: dark ? "#121418" : "#f3f4f7"
    readonly property color surface: dark ? "#1c1f26" : "#ffffff"
    readonly property color surfaceAlt: dark ? "#272b34" : "#e9ecf1"
    readonly property color border: dark ? "#363b46" : "#d4d8e0"
    readonly property color text: dark ? "#f2f4f8" : "#14171c"
    readonly property color textMuted: dark ? "#98a1b0" : "#5c6574"

    readonly property color primary: dark ? "#ef4444" : "#d32f2f"
    readonly property color primaryText: "#ffffff"
    readonly property color success: dark ? "#34c473" : "#1f8a4c"
    readonly property color warning: dark ? "#f5b041" : "#b8690a"
    readonly property color danger: dark ? "#ff6b6b" : "#c62828"

    // A real board looks the same in both themes.
    readonly property color boardBlack: "#1d1d1d"
    readonly property color boardCream: "#efe2c4"
    readonly property color boardRed: "#c62a2f"
    readonly property color boardGreen: "#1f8a4c"
    readonly property color boardWire: "#8d939b"
    readonly property color boardSurround: "#101010"
    readonly property color boardNumber: "#f2f2f2"
}
