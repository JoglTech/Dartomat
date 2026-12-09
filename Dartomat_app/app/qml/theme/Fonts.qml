pragma Singleton
import QtQuick

QtObject {
    // The platform's UI font (San Francisco on macOS/iOS, Roboto on Android).
    readonly property string family: Qt.application.font.family

    readonly property int sizeSmall: 13
    readonly property int sizeMedium: 16
    readonly property int sizeLarge: 22
    readonly property int sizeXLarge: 30
    readonly property int sizeHuge: 64
}
