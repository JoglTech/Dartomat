import QtQuick
pragma Singleton
QtObject {
    id: theme
    property color primaryColor: colors.accent
    property color secondaryColor: colors.accentAlt
    property color textColor: colors.textStrong
    property color backgroundColor: colors.bgTop
}
