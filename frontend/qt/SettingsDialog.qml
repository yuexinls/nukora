// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// Settings: a list of pages at the left, the chosen one at the right. Every
// change applies at once; Main.qml saves them.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Nukora
import NukoraStyle

Dialog {
    id: dialog

    required property Backend backend
    required property EmulatorView view
    property var shell: null  // the window (showController)
    property Metadata metadata: null
    property Achievements achievements: null

    title: qsTr("Settings")
    modal: true
    padding: 0
    topPadding: 0
    onClosed: backend.cancelCapture()
    function openPage(page) { tabs.currentIndex = page; open() }  // 5: achievements
    function step(by) { tabs.currentIndex = Math.max(0, Math.min(tabs.count - 1, tabs.currentIndex + by)) }

    // A scrolling page of settings.
    component Page: Flickable {
        default property alias rows: column.data
        contentWidth: width
        contentHeight: column.implicitHeight + Theme.spaceXl
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        ColumnLayout {
            id: column
            x: Theme.spaceXl
            width: parent.width - 2 * Theme.spaceXl
            spacing: 0
        }
    }
    component Group: Heading {
        font.pixelSize: Theme.title
        Layout.topMargin: Theme.spaceL
        Layout.bottomMargin: Theme.spaceXs
    }

    contentItem: Item {
        implicitHeight: 560
        implicitWidth: 820
        Rectangle { width: parent.width; height: 1; color: Theme.borderSubtle }

        ListView {
            id: tabs
            objectName: "settingsTabs"
            focus: true
            readonly property bool narrow: dialog.width < 720
            x: Theme.spaceM
            y: Theme.spaceM
            width: narrow ? 44 : 176
            height: parent.height - 2 * Theme.spaceM
            interactive: false
            activeFocusOnTab: true
            keyNavigationEnabled: true
            spacing: 2
            highlightMoveDuration: 0
            model: [
                { name: qsTr("Video"), icon: "monitor" },
                { name: qsTr("Consoles"), icon: "layers" },
                { name: qsTr("Audio"), icon: "volume-2" },
                { name: qsTr("Controls"), icon: "gamepad-2" },
                { name: qsTr("Library"), icon: "library" },
                { name: qsTr("Achievements"), icon: "trophy" }
            ]
            onCurrentIndexChanged: dialog.backend.cancelCapture()
            delegate: ItemDelegate {
                id: tab
                required property var modelData
                required property int index
                width: ListView.view.width
                highlighted: ListView.isCurrentItem
                text: tabs.narrow ? "" : modelData.name
                icon.name: modelData.icon
                focusPolicy: Qt.NoFocus
                onClicked: { tabs.currentIndex = index; tabs.forceActiveFocus() }
                FocusRing { anchors.margins: 0; radius: Theme.radiusInput; shown: tab.highlighted && tabs.activeFocus }
            }
        }
        Rectangle { x: tabs.x + tabs.width + Theme.spaceM; width: 1; height: parent.height; color: Theme.borderSubtle }

        StackLayout {
            anchors.fill: parent
            anchors.leftMargin: tabs.x + tabs.width + Theme.spaceM + 1
            anchors.topMargin: 1
            anchors.bottomMargin: 2
            currentIndex: tabs.currentIndex

            Page {  // Video
                SettingRow {
                    name: qsTr("Whole-pixel scaling")
                    note: qsTr("Every pixel is the same size. Off: the picture completely fills the window.")
                    Switch { checked: dialog.view.integerScale; onToggled: dialog.view.integerScale = checked }
                }
                SettingRow {
                    name: qsTr("TV pixel shape")
                    note: qsTr("Slightly wide pixels (8:7), like how a TV showed the NES and SNES.")
                    Switch { checked: dialog.view.tvShape; onToggled: dialog.view.tvShape = checked }
                }
                SettingRow {
                    name: qsTr("Smooth pixels")
                    Switch { checked: dialog.view.smoothPixels; onToggled: dialog.view.smoothPixels = checked }
                }
                Group { text: qsTr("Screen effects") }
                SettingRow {
                    enabled: dialog.view.effectsPossible
                    name: qsTr("TV look")
                    note: qsTr("For the NES, the SNES and the Super Game Boy: the lines, color stripes and glow of a CRT TV. The 'Strong' option adds a curvy look and blurring effect. It works better at a large size.")
                    ComboBox {
                        objectName: "tvEffect"
                        implicitWidth: 130
                        model: [qsTr("Off"), qsTr("Light"), qsTr("Standard"), qsTr("Strong")]
                        currentIndex: dialog.view.tvEffect
                        onActivated: (i) => dialog.view.tvEffect = i
                    }
                }
                SettingRow {
                    enabled: dialog.view.effectsPossible
                    name: qsTr("Handheld screen look")
                    note: qsTr("For the Game Boy and Game Boy Color: the thin grid between the pixels, the shadow on the screen and the Game Boy Color's red, green and blue lines.")
                    ComboBox {
                        objectName: "lcdEffect"
                        implicitWidth: 130
                        model: [qsTr("Off"), qsTr("Light"), qsTr("Standard"), qsTr("Strong")]
                        currentIndex: dialog.view.lcdEffect
                        onActivated: (i) => dialog.view.lcdEffect = i
                    }
                }
                SettingRow {
                    visible: dialog.shell !== null
                    name: qsTr("Show the controller")
                    note: qsTr("A small controller over the game that shows what the first player is pressing, for videos and streams. While being in Race mode, it sits next to the game.")
                    ComboBox {
                        objectName: "showController"
                        implicitWidth: 150
                        model: [qsTr("Off"), qsTr("Xbox"), qsTr("PlayStation")]
                        currentIndex: dialog.shell ? dialog.shell.showController : 0
                        onActivated: (i) => dialog.shell.showController = i
                    }
                }
                SettingRow {
                    name: qsTr("Screenshots at the size shown on screen")
                    note: qsTr("F12 saves the picture as you see it while playing but without any screen effects, with the same scaling and smoothing. Off: saves the picture at the console's original resolution.")
                    Switch {
                        objectName: "screenshotsAsShown"
                        checked: dialog.backend.screenshotsAsShown
                        onToggled: dialog.backend.screenshotsAsShown = checked
                    }
                }
            }

            Page {  // Consoles
                Group { text: "NES" }
                SettingRow {
                    name: qsTr("No sprite limit")
                    note: qsTr("Less flicker: draws every sprite instead of the NES's 8 per line. Only the picture changes, with games running exactly the same.")
                    Switch { objectName: "noSpriteLimit"; checked: dialog.backend.noSpriteLimit; onToggled: dialog.backend.noSpriteLimit = checked }
                }
                Group { text: "Game Boy" }
                SettingRow {
                    name: qsTr("Palette")
                    ComboBox {
                        objectName: "gbPalette"
                        implicitWidth: 210
                        model: [qsTr("Green (the DMG's screen)"), qsTr("Gray"), qsTr("Game Boy Pocket")]
                        currentIndex: dialog.backend.gbPalette
                        onActivated: (i) => dialog.backend.gbPalette = i
                    }
                }
                SettingRow {
                    name: qsTr("LCD ghosting")
                    note: qsTr("Blends every frame with the previous frame, just like the old Game Boy screen does. Some games actually purposefully flicker sprites to make them appear transparent: this is how they are meant to look. Realistic blends odd and even lines one after the other: flashes show very thin horizontal lines.")
                    ComboBox {
                        objectName: "gbGhosting"
                        implicitWidth: 130
                        model: [qsTr("Off"), qsTr("Simple"), qsTr("Realistic")]
                        currentIndex: dialog.backend.gbGhosting
                        onActivated: (i) => dialog.backend.gbGhosting = i
                    }
                }
                SettingRow {
                    readonly property bool found: dialog.visible && (dialog.backend.gbBootRomFound("dmg_boot.bin")
                                                                      || dialog.backend.gbBootRomFound("cgb_boot.bin"))
                    enabled: found
                    name: qsTr("Show the Nintendo logo at the start")
                    note: found ? qsTr("Runs the console's own start-up program from your firmware folder. Applies from the next game you start.")
                                : qsTr("Needs dmg_boot.bin or cgb_boot.bin in the firmware folder.")
                    Switch { objectName: "gbBootRom"; checked: parent.parent.found && dialog.backend.gbBootRom; onToggled: dialog.backend.gbBootRom = checked }
                }
                SettingRow {
                    name: qsTr("Keep the sound hardware's clicks")
                    note: qsTr("The real console's sound circuit changes according to the volume of each channel, so it produces a subtle click or pop sound at the beginning of each note. Off: the same music without them.")
                    Switch { objectName: "gbHardwareClicks"; checked: dialog.backend.gbHardwareClicks; onToggled: dialog.backend.gbHardwareClicks = checked }
                }
                Group { text: "Super Game Boy" }
                SettingRow {
                    name: qsTr("Play games made for it on a Super Game Boy")
                    note: qsTr("Their border and their colors, same as on the SNES. The first Super Game Boy had the games run 2.4% faster than normal; the second SGB model fixed that. Applies from the next game you start.")
                    ComboBox {
                        objectName: "gbSuper"
                        implicitWidth: 180
                        model: [qsTr("Off"), qsTr("Super Game Boy"), qsTr("Super Game Boy 2")]
                        currentIndex: dialog.backend.gbSuper
                        onActivated: (i) => dialog.backend.gbSuper = i
                    }
                }
                SettingRow {
                    id: superProgram
                    readonly property int model: Math.max(1, dialog.backend.gbSuper)
                    readonly property bool found: dialog.visible && dialog.backend.gbSuperFound(model)
                    enabled: dialog.backend.gbSuper > 0 && found
                    name: qsTr("Run the cartridge's own program")
                    note: found ? qsTr("The real thing on Nukora's SNES: its intro, sounds, borders, and its menu (L and R together). Off: Nukora's own version, which starts immediately and lets up to four players play.")
                                : model === 2 ? qsTr("Needs sgb2.rom and sgb2_boot.bin in the firmware folder. Without them, Nukora's own version shows the games' borders and colors.")
                                              : qsTr("Needs sgb1.rom and sgb_boot.bin in the firmware folder. Without them, Nukora's own version shows the games' borders and colors.")
                    Switch { objectName: "gbSuperProgram"; checked: superProgram.found && dialog.backend.gbSuperProgram; onToggled: dialog.backend.gbSuperProgram = checked }
                }
                SettingRow {
                    enabled: superProgram.enabled && dialog.backend.gbSuperProgram
                    name: qsTr("Play every Game Boy game on it")
                    note: qsTr("Also the ones not made for that purpose: they will use the program's own colors and borders, like when you put any Game Boy cartridge into an actual one.")
                    Switch { objectName: "gbSuperAll"; checked: dialog.backend.gbSuperAll; onToggled: dialog.backend.gbSuperAll = checked }
                }
                SettingRow {
                    enabled: dialog.backend.gbSuper > 0
                    name: qsTr("Also for Game Boy Color games that support both")
                    note: qsTr("Off: those play on the Game Boy Color, like usual.")
                    Switch { objectName: "gbSuperDual"; checked: dialog.backend.gbSuperDual; onToggled: dialog.backend.gbSuperDual = checked }
                }
                Group { text: "Game Boy Color" }
                SettingRow {
                    name: qsTr("Color correction")
                    note: qsTr("Shows colors as the Game Boy Color's screen did, which are softer and slightly mixed. Off: the raw colors which are brighter and more saturated.")
                    Switch { objectName: "gbColorCorrection"; checked: dialog.backend.gbColorCorrection; onToggled: dialog.backend.gbColorCorrection = checked }
                }
                SettingRow {
                    readonly property bool found: dialog.visible && dialog.backend.gbBootRomFound("cgb_boot.bin")
                    enabled: found
                    name: qsTr("Colorize Game Boy games")
                    note: found ? qsTr("Plays the original Game Boy games as if they were on a Game Boy Color; its start-up program selects the colors itself. Applies from the next game you start.")
                                : qsTr("Needs cgb_boot.bin in the firmware folder.")
                    Switch { objectName: "gbColorize"; checked: parent.parent.found && dialog.backend.gbColorize; onToggled: dialog.backend.gbColorize = checked }
                }
            }

            Page {  // Audio
                SettingRow {
                    name: qsTr("Volume")
                    Row {
                        spacing: Theme.spaceM
                        Slider {
                            id: volume
                            objectName: "volumeSlider"
                            width: 220
                            from: 0
                            to: 100
                            stepSize: 5
                            value: dialog.backend.volume
                            onMoved: dialog.backend.volume = value
                        }
                        Label { anchors.verticalCenter: parent.verticalCenter; width: 44; text: Math.round(volume.value) + " %"; horizontalAlignment: Text.AlignRight; color: Theme.textSecondary }
                    }
                }
                SettingRow {
                    name: qsTr("Mute")
                    Switch { checked: dialog.backend.muted; onToggled: dialog.backend.muted = checked }
                }
            }

            Page {  // Controls
                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.spaceM
                    Layout.bottomMargin: Theme.spaceM
                    spacing: Theme.spaceS
                    TabBar {
                        id: device
                        objectName: "deviceTabs"
                        TabButton { text: qsTr("Keyboard") }
                        TabButton { text: qsTr("Gamepad") }
                        onCurrentIndexChanged: dialog.backend.cancelCapture()
                    }
                    Item { Layout.fillWidth: true }
                    ComboBox {
                        id: controller
                        objectName: "controllerChoice"
                        visible: !allButtons.checked
                        implicitWidth: 170
                        model: [qsTr("NES controller"), qsTr("SNES controller"), qsTr("Game Boy")]
                        // (The controller of the game being played, at first.)
                        currentIndex: dialog.backend.systemId === "snes" ? 1 : dialog.backend.systemId.startsWith("gb") ? 2 : 0
                        onActivated: dialog.backend.cancelCapture()
                    }
                    Button { id: allButtons; objectName: "allButtons"; icon.name: "list"; text: dialog.width > 860 ? qsTr("All buttons") : ""; checkable: true }
                }
                ControllerMap {
                    objectName: "controllerMap"
                    visible: !allButtons.checked
                    Layout.alignment: Qt.AlignHCenter
                    backend: dialog.backend
                    pad: device.currentIndex === 1
                    system: ["nes", "snes", "gb"][controller.currentIndex]
                }
                Repeater {
                    model: allButtons.checked ? dialog.backend.bindableRoles() : []
                    delegate: RowLayout {
                        id: roleRow
                        required property var modelData
                        readonly property int role: modelData.role
                        readonly property bool pad: device.currentIndex === 1
                        readonly property bool capturing: dialog.backend.captureRole === role && dialog.backend.capturePad === pad
                        Layout.fillWidth: true
                        Layout.bottomMargin: 6
                        spacing: Theme.spaceS
                        Label { text: roleRow.modelData.label; Layout.preferredWidth: 100; color: Theme.textSecondary }
                        Button {
                            Layout.fillWidth: true
                            highlighted: roleRow.capturing
                            text: {
                                dialog.backend.bindingsRevision
                                if (roleRow.capturing) return "\u2026"
                                const t = roleRow.pad ? dialog.backend.buttonsText(roleRow.role) : dialog.backend.keysText(roleRow.role)
                                return t === "" ? "\u2014" : t
                            }
                            onClicked: roleRow.capturing ? dialog.backend.cancelCapture() : dialog.backend.startCapture(roleRow.role, roleRow.pad)
                        }
                        ToolButton { icon.name: "x"; iconSize: 15; onClicked: dialog.backend.clearBinding(roleRow.role, roleRow.pad) }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.spaceM
                    Label {  // what to do now (only while waiting)
                        Layout.fillWidth: true
                        color: Theme.brandHighlight
                        text: dialog.backend.captureRole < 0 ? ""
                              : dialog.backend.capturePad ? qsTr("Press a gamepad button  \u00b7  Esc cancels")
                                                          : qsTr("Press a key  \u00b7  Esc cancels")
                    }
                    Button { icon.name: "rotate-cw"; text: qsTr("Restore defaults"); onClicked: dialog.backend.resetBindings() }
                }
            }

            Page {  // Library
                SettingRow {
                    enabled: dialog.metadata !== null
                    name: qsTr("Download names and box art")
                    note: qsTr("From libretro's game database and thumbnails.")
                    Switch { checked: dialog.metadata !== null && dialog.metadata.enabled; onToggled: dialog.metadata.enabled = checked }
                }
            }

            Page {  // Achievements
                id: achPage
                readonly property var ach: dialog.achievements
                readonly property bool signedIn: ach !== null && ach.loggedIn
                Group { text: "RetroAchievements" }
                Label {
                    visible: achPage.ach === null
                    color: Theme.textSecondary
                    text: qsTr("Not available in this build.")
                }
                ColumnLayout {
                    visible: achPage.ach !== null && !achPage.signedIn
                    Layout.topMargin: Theme.spaceS
                    spacing: Theme.spaceS
                    Label { text: qsTr("Earn achievements as you play. Your password only goes to RetroAchievements."); color: Theme.textSecondary; Layout.fillWidth: true; wrapMode: Text.WordWrap; Layout.bottomMargin: 4 }
                    TextField { id: raUser; objectName: "raUser"; Layout.preferredWidth: 300; placeholderText: qsTr("User name"); Keys.onReturnPressed: raPassword.forceActiveFocus() }
                    TextField {
                        id: raPassword
                        objectName: "raPassword"
                        Layout.preferredWidth: 300
                        placeholderText: qsTr("Password")
                        echoMode: TextInput.Password
                        onAccepted: signIn.clicked()
                    }
                    RowLayout {
                        Layout.topMargin: Theme.spaceXs
                        spacing: Theme.spaceM
                        Button {
                            id: signIn
                            highlighted: true
                            text: qsTr("Sign in")
                            enabled: dialog.achievements !== null && !dialog.achievements.busy
                            onClicked: { raError.text = ""; dialog.achievements.login(raUser.text, raPassword.text) }
                        }
                        BusyIndicator { running: dialog.achievements !== null && dialog.achievements.busy; visible: running }
                    }
                    Label { id: raError; objectName: "raError"; visible: text !== ""; color: Theme.danger; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    Connections {
                        target: dialog.achievements
                        ignoreUnknownSignals: true
                        function onLoginFailed(why) { raError.text = why }
                        function onUserChanged() { raPassword.text = "" }
                    }
                }
                SettingRow {
                    visible: achPage.signedIn
                    name: achPage.signedIn ? achPage.ach.userName : ""
                    note: achPage.signedIn ? qsTr("%1 points  \u00b7  Softcore").arg(achPage.ach.score) : ""
                    Button { text: qsTr("Sign out"); onClicked: dialog.achievements.logout() }
                }
            }
        }
    }
}
