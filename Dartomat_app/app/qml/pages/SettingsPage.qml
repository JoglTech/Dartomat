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

                AppSwitch {
                    Layout.fillWidth: true
                    text: qsTr("Reconnect to the last board on start")
                    checked: SettingsController.autoConnectDevice
                    onToggled: SettingsController.autoConnectDevice = checked
                }

                AppSwitch {
                    Layout.fillWidth: true
                    text: qsTr("Board simulator (for testing without hardware)")
                    checked: SettingsController.boardSimulatorEnabled
                    onToggled: SettingsController.boardSimulatorEnabled = checked
                }
                Label {
                    Layout.fillWidth: true
                    visible: SettingsController.boardSimulatorEnabled
                    text: qsTr("“Dartomat Simulator” now shows up in the search. While connected, darts entered in a game go through the simulated board like real hits.")
                    color: Theme.colors.textMuted
                    font.pixelSize: Theme.fonts.sizeSmall
                    wrapMode: Text.WordWrap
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

                Label {
                    Layout.fillWidth: true
                    text: qsTr("X01 starts with these. The other games remember the options they were last played with.")
                    color: Theme.colors.textMuted
                    font.pixelSize: Theme.fonts.sizeSmall
                    wrapMode: Text.WordWrap
                }

                GameOptionsEditor {
                    Layout.fillWidth: true
                    gameType: GameController.GameType.X01
                    options: Theme.defaultGameOptions(GameController.GameType.X01)
                    onOptionsEdited: (options) => {
                        SettingsController.defaultStartingScore = options.startingScore
                        SettingsController.defaultCheckInRule = options.checkInRule
                        SettingsController.defaultCheckoutRule = options.checkoutRule
                        SettingsController.defaultLegsToWinSet = options.legsToWinSet
                        SettingsController.defaultSetsToWinMatch = options.setsToWinMatch
                    }
                }

                AppButton {
                    Layout.alignment: Qt.AlignRight
                    kind: AppButton.Flat
                    text: qsTr("Reset to defaults")
                    onClicked: SettingsController.resetToDefaults()
                }
            }

            // --- Cameras on this computer (all-in-one mode) ----------------
            SectionCard {
                id: camerasCard
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 1
                Layout.columnSpan: grid.columns
                visible: DeviceController.localDetectionSupported
                title: qsTr("Cameras on this computer")

                readonly property var chosen: SettingsController.localCameraIds

                AppSwitch {
                    Layout.fillWidth: true
                    text: qsTr("Detect darts with cameras on this computer")
                    checked: SettingsController.localDetectionEnabled
                    onToggled: SettingsController.localDetectionEnabled = checked
                }

                Label {
                    Layout.fillWidth: true
                    text: SettingsController.localDetectionEnabled
                          ? qsTr("Choose 2 or 3 cameras connected to this computer, then search for boards and connect to “Cameras (local)”.")
                          : qsTr("Instead of a Dartomat board, the app can detect the darts itself with 2 or 3 cameras connected to this computer.")
                    color: Theme.colors.textMuted
                    font.pixelSize: Theme.fonts.sizeSmall
                    wrapMode: Text.WordWrap
                }

                // Everything below only while it's switched on.
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: SettingsController.localDetectionEnabled
                    spacing: Theme.spacing

                    RowLayout {
                        Layout.fillWidth: true
                        AppButton {
                            text: qsTr("Find cameras")
                            enabled: !DeviceController.findingLocalCameras
                            onClicked: DeviceController.findLocalCameras()
                        }
                        BusyIndicator {
                            visible: DeviceController.findingLocalCameras
                            running: visible
                            implicitWidth: 32
                            implicitHeight: 32
                        }
                        Item {
                            Layout.fillWidth: true
                        }
                    }

                    Repeater {
                        model: DeviceController.localCameras
                        AppSwitch {
                            required property var modelData
                            Layout.fillWidth: true
                            text: modelData.name
                            checked: camerasCard.chosen.indexOf(modelData.id) >= 0
                            onToggled: {
                                const ids = SettingsController.localCameraIds.filter(id => id !== modelData.id)
                                if (checked)
                                    ids.push(modelData.id)
                                SettingsController.localCameraIds = ids
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: SettingsController.localReplayFolder.length === 0
                        text: SettingsController.localCameraIds.length < 2
                              ? qsTr("Choose at least 2 cameras.")
                              : qsTr("%1 cameras chosen.").arg(SettingsController.localCameraIds.length)
                        color: SettingsController.localCameraIds.length < 2 ? Theme.colors.warning : Theme.colors.textMuted
                        font.pixelSize: Theme.fonts.sizeSmall
                        wrapMode: Text.WordWrap
                    }

                    Label {
                        Layout.fillWidth: true
                        Layout.topMargin: Theme.spacing
                        text: qsTr("For testing: play a recording instead (its folder)")
                        color: Theme.colors.text
                        wrapMode: Text.WordWrap
                    }
                    TextField {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.touchTarget
                        text: SettingsController.localReplayFolder
                        placeholderText: qsTr("Empty: use the cameras")
                        onEditingFinished: SettingsController.localReplayFolder = text.trim()
                    }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Changes take effect at the next connect.")
                        color: Theme.colors.textMuted
                        font.pixelSize: Theme.fonts.sizeSmall
                        wrapMode: Text.WordWrap
                    }
                }
            }

            // --- About ----------------------------------------------------
            Label {
                Layout.fillWidth: true
                Layout.columnSpan: grid.columns
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("%1 %2").arg(Qt.application.name).arg(Qt.application.version)
                color: Theme.colors.textMuted
                font.pixelSize: Theme.fonts.sizeSmall
            }
        }
    }
}
