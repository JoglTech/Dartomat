import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dartomat

Page {
    id: root

    signal backClicked()

    readonly property bool wide: width >= Theme.wideBreakpoint
    readonly property bool connected: DeviceController.connectionState === DeviceController.ConnectionState.Connected
    readonly property bool connecting: DeviceController.connectionState === DeviceController.ConnectionState.Connecting

    background: Rectangle {
        color: Theme.colors.background
    }

    header: PageHeader {
        title: qsTr("Settings")
        onBackClicked: root.backClicked()
    }

    Flickable {
        anchors.fill: parent
        contentHeight: grid.implicitHeight + 2 * Theme.padding
        clip: true
        ScrollBar.vertical: ScrollBar {}

        GridLayout {
            id: grid
            x: Theme.padding
            y: Theme.padding
            width: parent.width - 2 * Theme.padding
            columns: root.wide ? 2 : 1
            columnSpacing: Theme.padding
            rowSpacing: Theme.padding

            // --- Board ----------------------------------------------------
            SectionCard {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 1
                Layout.rowSpan: root.wide ? 2 : 1
                title: qsTr("Board")

                RowLayout {
                    Layout.fillWidth: true
                    ConnectionIndicator {
                        Layout.fillWidth: true
                        enabled: false
                    }
                    AppButton {
                        visible: root.connected || root.connecting
                        kind: AppButton.Danger
                        text: qsTr("Disconnect")
                        onClicked: DeviceController.disconnectFromDevice()
                    }
                }

                Label {
                    Layout.fillWidth: true
                    visible: root.connected && DeviceController.boardModel.length > 0
                    text: qsTr("Model %1 · Firmware %2").arg(DeviceController.boardModel).arg(DeviceController.firmwareVersion)
                    color: Theme.colors.textMuted
                    font.pixelSize: Theme.fonts.sizeSmall
                    wrapMode: Text.WordWrap
                }

                Label {
                    Layout.fillWidth: true
                    visible: DeviceController.lastError.length > 0
                    text: DeviceController.lastError
                    color: Theme.colors.danger
                    font.pixelSize: Theme.fonts.sizeSmall
                    wrapMode: Text.WordWrap
                }

                AppButton {
                    Layout.fillWidth: true
                    visible: !root.connected
                    kind: DeviceController.scanning ? AppButton.Secondary : AppButton.Primary
                    text: DeviceController.scanning ? qsTr("Stop searching") : qsTr("Search for boards")
                    onClicked: DeviceController.scanning ? DeviceController.stopScan() : DeviceController.startScan()
                }

                BusyIndicator {
                    Layout.alignment: Qt.AlignHCenter
                    visible: DeviceController.scanning
                    running: visible
                    implicitWidth: 32
                    implicitHeight: 32
                }

                Repeater {
                    model: root.connected ? [] : DeviceController.devices
                    RowLayout {
                        required property int index
                        required property var modelData
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: parent.modelData.name.length > 0 ? parent.modelData.name : qsTr("Unnamed board")
                            color: Theme.colors.text
                            elide: Text.ElideRight
                        }
                        AppButton {
                            text: qsTr("Connect")
                            enabled: !root.connecting
                            onClicked: DeviceController.connectToDevice(parent.index)
                        }
                    }
                }

                Label {
                    Layout.fillWidth: true
                    visible: !root.connected && !DeviceController.scanning && DeviceController.devices.length === 0
                    text: qsTr("Turn the board on and search for it. No board? Enter darts by hand during the game.")
                    color: Theme.colors.textMuted
                    font.pixelSize: Theme.fonts.sizeSmall
                    wrapMode: Text.WordWrap
                }

                Switch {
                    id: autoConnectSwitch
                    Layout.fillWidth: true
                    text: qsTr("Reconnect to the last board on start")
                    checked: SettingsController.autoConnectDevice
                    onToggled: SettingsController.autoConnectDevice = checked

                    // The Basic style's switch doesn't read well on the dark
                    // palette, so draw a simple themed one.
                    indicator: Rectangle {
                        x: autoConnectSwitch.leftPadding
                        anchors.verticalCenter: parent.verticalCenter
                        implicitWidth: 44
                        implicitHeight: 26
                        radius: 13
                        color: autoConnectSwitch.checked ? Theme.colors.primary : Theme.colors.surfaceAlt
                        border.color: autoConnectSwitch.checked ? Theme.colors.primary : Theme.colors.border

                        Rectangle {
                            x: autoConnectSwitch.checked ? parent.width - width - 3 : 3
                            anchors.verticalCenter: parent.verticalCenter
                            width: 20
                            height: 20
                            radius: 10
                            color: "#ffffff"
                            Behavior on x { NumberAnimation { duration: 120 } }
                        }
                    }
                    contentItem: Label {
                        leftPadding: autoConnectSwitch.indicator.width + autoConnectSwitch.spacing
                        text: autoConnectSwitch.text
                        color: Theme.colors.text
                        wrapMode: Text.WordWrap
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            // --- Appearance -----------------------------------------------
            SectionCard {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 1
                title: qsTr("Appearance")

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: [
                            { text: qsTr("System"), value: SettingsController.Theme.System },
                            { text: qsTr("Light"), value: SettingsController.Theme.Light },
                            { text: qsTr("Dark"), value: SettingsController.Theme.Dark }
                        ]
                        AppButton {
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: modelData.text
                            checkable: true
                            checked: SettingsController.theme === modelData.value
                            onClicked: SettingsController.theme = modelData.value
                        }
                    }
                }
            }

            // --- Game defaults --------------------------------------------
            SectionCard {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 1
                title: qsTr("New game defaults")

                MatchConfigEditor {
                    Layout.fillWidth: true
                    startingScore: SettingsController.defaultStartingScore
                    checkoutRule: SettingsController.defaultCheckoutRule
                    legsToWinSet: SettingsController.defaultLegsToWinSet
                    setsToWinMatch: SettingsController.defaultSetsToWinMatch
                    onStartingScoreEdited: (value) => SettingsController.defaultStartingScore = value
                    onCheckoutRuleEdited: (value) => SettingsController.defaultCheckoutRule = value
                    onLegsToWinSetEdited: (value) => SettingsController.defaultLegsToWinSet = value
                    onSetsToWinMatchEdited: (value) => SettingsController.defaultSetsToWinMatch = value
                }

                AppButton {
                    Layout.alignment: Qt.AlignRight
                    kind: AppButton.Flat
                    text: qsTr("Reset to defaults")
                    onClicked: SettingsController.resetToDefaults()
                }
            }
        }
    }
}
