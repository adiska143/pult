import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 620
    height: 630
    minimumWidth: 560
    minimumHeight: 600
    visible: true
    title: "Pult"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    property bool revealPassword: false
    // Which value was copied last, so its button can say so for a moment.
    property string copiedField: ""

    Timer {
        id: copiedTimer
        interval: 1400
        onTriggered: win.copiedField = ""
    }

    Shortcut { sequence: "Space"; onActivated: backend.toggle() }
    Shortcut { sequence: "R"; onActivated: backend.refresh() }
    Shortcut { sequence: "G"; onActivated: backend.gameMode = !backend.gameMode }
    Shortcut { sequence: "?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; onActivated: Qt.quit() }

    Component.onCompleted: backend.setActive(true)
    onActiveChanged: backend.setActive(active)

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 26
            spacing: 14

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Label {
                    text: "Pult"
                    font.pixelSize: 26
                    font.bold: true
                }

                Item { Layout.fillWidth: true }

                Rectangle {
                    implicitWidth: statusRow.implicitWidth + 24
                    implicitHeight: 30
                    radius: theme.radius
                    color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.08)

                    RowLayout {
                        id: statusRow
                        anchors.centerIn: parent
                        spacing: 8

                        Rectangle {
                            Layout.preferredWidth: 8
                            Layout.preferredHeight: 8
                            radius: 4
                            color: backend.running ? theme.colors.green : theme.colors.muted
                        }
                        Label {
                            text: backend.running ? qsTr("Running") : qsTr("Stopped")
                            font.pixelSize: 13
                        }
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("Access this computer from your phone")
                color: theme.colors.muted
                font.pixelSize: 14
            }

            // The connection details, one row each. A GridLayout keeps the
            // values in one column whatever the buttons beside them measure.
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: details.implicitHeight + 36
                radius: theme.radius
                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, theme.light ? 0.04 : 0.06)
                border.width: 1
                border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.10)

                GridLayout {
                    id: details
                    anchors.fill: parent
                    anchors.margins: 18
                    columns: 3
                    columnSpacing: 12
                    rowSpacing: 12

                    Label {
                        Layout.preferredWidth: 120
                        text: qsTr("Address")
                        color: theme.colors.muted
                        font.pixelSize: 13
                    }
                    Label {
                        objectName: "addressValue"
                        Layout.fillWidth: true
                        text: backend.address
                        font.family: "monospace"
                        font.pixelSize: 15
                        elide: Text.ElideRight
                    }
                    RowLayout {
                        spacing: 4
                        Button {
                            objectName: "copyAddressButton"
                            flat: true
                            text: win.copiedField === "address" ? qsTr("Copied") : qsTr("Copy")
                            Material.roundedScale: theme.radius
                            onClicked: {
                                backend.copyAddress()
                                win.copiedField = "address"
                                copiedTimer.restart()
                            }
                        }
                    }

                    Label {
                        Layout.preferredWidth: 120
                        text: qsTr("User")
                        color: theme.colors.muted
                        font.pixelSize: 13
                    }
                    Label {
                        objectName: "userValue"
                        Layout.fillWidth: true
                        text: backend.username
                        font.family: "monospace"
                        font.pixelSize: 15
                        elide: Text.ElideRight
                    }
                    // Keeps the rows in the grid's three columns.
                    Item {}

                    Label {
                        Layout.preferredWidth: 120
                        text: qsTr("Password")
                        color: theme.colors.muted
                        font.pixelSize: 13
                    }
                    Label {
                        objectName: "passwordValue"
                        Layout.fillWidth: true
                        text: win.revealPassword ? backend.password : "••••••••••"
                        font.family: "monospace"
                        font.pixelSize: 15
                        elide: Text.ElideRight
                    }
                    RowLayout {
                        spacing: 4
                        Button {
                            objectName: "revealButton"
                            flat: true
                            text: win.revealPassword ? qsTr("Hide") : qsTr("Show")
                            Material.roundedScale: theme.radius
                            onClicked: win.revealPassword = !win.revealPassword
                        }
                        Button {
                            objectName: "copyPasswordButton"
                            flat: true
                            text: win.copiedField === "password" ? qsTr("Copied") : qsTr("Copy")
                            Material.roundedScale: theme.radius
                            onClicked: {
                                backend.copyPassword()
                                win.copiedField = "password"
                                copiedTimer.restart()
                            }
                        }
                    }
                }
            }

            // Reaching this machine from outside the home network. Tailscale
            // gives it a private address that works anywhere, with no port
            // forwarding and no open ports.
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: remote.implicitHeight + 32
                radius: theme.radius
                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, theme.light ? 0.04 : 0.06)
                border.width: 1
                border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.10)

                ColumnLayout {
                    id: remote
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true

                        Label {
                            text: qsTr("From anywhere")
                            font.pixelSize: 14
                            font.bold: true
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            text: "Tailscale"
                            color: theme.colors.muted
                            font.pixelSize: 12
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        visible: backend.tailscaleConnected
                        spacing: 12

                        Label {
                            Layout.preferredWidth: 130
                            text: qsTr("Tailscale address")
                            color: theme.colors.muted
                            font.pixelSize: 13
                        }
                        Label {
                            objectName: "tailscaleAddress"
                            Layout.fillWidth: true
                            text: backend.tailscaleAddress
                            font.family: "monospace"
                            font.pixelSize: 15
                            elide: Text.ElideRight
                        }
                        Button {
                            objectName: "copyTailscaleButton"
                            flat: true
                            text: win.copiedField === "tailscale" ? qsTr("Copied") : qsTr("Copy")
                            Material.roundedScale: theme.radius
                            onClicked: {
                                backend.copyTailscale()
                                win.copiedField = "tailscale"
                                copiedTimer.restart()
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: !backend.tailscaleConnected && !backend.tailscaleBusy
                        text: backend.tailscaleInstalled
                              ? qsTr("Turn Tailscale on to reach this computer from any network.")
                              : qsTr("Tailscale is not installed. Pult can install it and turn it on.")
                        color: theme.colors.muted
                        wrapMode: Text.WordWrap
                        font.pixelSize: 13
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: backend.tailscaleBusy
                        text: qsTr("Turning on Tailscale…")
                        color: theme.colors.muted
                        font.pixelSize: 13
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        visible: !backend.tailscaleConnected
                        spacing: 8

                        Button {
                            id: tailscaleButton
                            objectName: "tailscaleButton"
                            text: backend.tailscaleInstalled ? qsTr("Connect") : qsTr("Install and turn on")
                            enabled: !backend.tailscaleBusy
                            flat: false
                            Material.roundedScale: theme.radius
                            onClicked: backend.enableTailscale()
                            contentItem: Label {
                                text: tailscaleButton.text
                                font: tailscaleButton.font
                                color: theme.foreground
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                        Button {
                            objectName: "tailscaleLoginButton"
                            visible: backend.tailscaleLoginUrl !== ""
                            text: qsTr("Open the login page")
                            flat: true
                            Material.roundedScale: theme.radius
                            onClicked: Qt.openUrlExternally(backend.tailscaleLoginUrl)
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: backend.tailscaleError !== ""
                        text: qsTr("Tailscale did not turn on: %1").arg(backend.tailscaleError)
                        color: theme.colors.red
                        wrapMode: Text.WordWrap
                        font.pixelSize: 12
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                ColumnLayout {
                    spacing: 2

                    Label {
                        text: qsTr("Game mode")
                        font.pixelSize: 14
                    }
                    Label {
                        Layout.fillWidth: true
                        text: backend.restartNeeded
                              ? qsTr("Restart the server to apply the mode.")
                              : qsTr("60 fps and GPU encoding instead of 30 fps")
                        color: backend.restartNeeded ? theme.colors.yellow : theme.colors.muted
                        wrapMode: Text.WordWrap
                        font.pixelSize: 12
                    }
                }
                Item { Layout.fillWidth: true }

                Button {
                    objectName: "restartButton"
                    visible: backend.restartNeeded
                    text: qsTr("Restart")
                    flat: true
                    Material.roundedScale: theme.radius
                    onClicked: backend.restart()
                }

                Switch {
                    objectName: "gameModeSwitch"
                    checked: backend.gameMode
                    onToggled: backend.gameMode = checked
                }
            }

            Label {
                Layout.fillWidth: true
                visible: !backend.installed
                text: qsTr("wayvnc is not installed. Install it with: sudo pacman -S wayvnc")
                color: theme.colors.yellow
                wrapMode: Text.WordWrap
                font.pixelSize: 13
            }

            Label {
                Layout.fillWidth: true
                visible: backend.installed && !backend.configured
                text: qsTr("No wayvnc settings in %1. Run the setup script first.").arg("~/.config/wayvnc/config")
                color: theme.colors.yellow
                wrapMode: Text.WordWrap
                font.pixelSize: 13
            }

            Label {
                Layout.fillWidth: true
                visible: backend.installed && backend.configured && backend.startFailed
                text: qsTr("wayvnc did not start. Check that port %1 is free and the Hyprland session is running.").arg(backend.port)
                color: theme.colors.red
                wrapMode: Text.WordWrap
                font.pixelSize: 13
            }

            Item { Layout.fillHeight: true }

            Button {
                id: powerButton
                objectName: "powerButton"
                Layout.fillWidth: true
                implicitHeight: 48
                text: backend.running ? qsTr("Stop") : qsTr("Start")
                highlighted: true
                enabled: backend.running || (backend.installed && backend.configured)
                Material.roundedScale: theme.radius
                onClicked: backend.toggle()
                // Material colors a highlighted button's caption by its own rule.
                contentItem: Label {
                    text: powerButton.text
                    font: powerButton.font
                    color: theme.accentForeground
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("Connect from AVNC or bVNC using this address")
                color: theme.colors.muted
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 12
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            // A popup is not an Item and doesn't inherit the window's mirroring.
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                model: [
                    { keys: "Space", action: qsTr("Start or stop the server") },
                    { keys: "R", action: qsTr("Refresh the status") },
                    { keys: "G", action: qsTr("Turn game mode on or off") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 64
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}
