import QtQuick
import QtQuick.Controls
import Dartomat

// Themed button with a minimum touch-friendly height. `kind` picks the
// look; a checkable button shows its checked state in the primary color
// (used for segmented toggles).
Button {
    id: control

    enum Kind {
        Primary,
        Secondary,
        Danger,
        Flat
    }

    property int kind: AppButton.Secondary
    property color textColor: {
        if (control.checked || control.kind === AppButton.Primary)
            return Theme.colors.primaryText
        if (control.kind === AppButton.Danger)
            return Theme.colors.danger
        return Theme.colors.text
    }

    implicitHeight: Math.max(Theme.touchTarget, implicitContentHeight + topPadding + bottomPadding)
    implicitWidth: Math.max(Theme.touchTarget, implicitContentWidth + leftPadding + rightPadding)
    padding: 8
    leftPadding: 14
    rightPadding: 14
    font.pixelSize: Theme.fonts.sizeMedium
    font.bold: kind === AppButton.Primary
    focusPolicy: Qt.TabFocus

    contentItem: Text {
        text: control.text
        font: control.font
        color: control.textColor
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        opacity: control.enabled ? 1.0 : 0.4
    }

    background: Rectangle {
        radius: Theme.radius
        color: {
            if (control.checked || control.kind === AppButton.Primary)
                return control.down ? Qt.darker(Theme.colors.primary, 1.2) : Theme.colors.primary
            if (control.kind === AppButton.Flat || control.kind === AppButton.Danger)
                return control.down || control.hovered ? Theme.colors.surfaceAlt : "transparent"
            return control.down ? Qt.darker(Theme.colors.surfaceAlt, 1.15)
                 : control.hovered ? Qt.lighter(Theme.colors.surfaceAlt, Theme.colors.dark ? 1.15 : 1.03)
                 : Theme.colors.surfaceAlt
        }
        border.width: control.kind === AppButton.Danger ? 1 : 0
        border.color: Theme.colors.danger
        opacity: control.enabled ? 1.0 : 0.5
    }
}
