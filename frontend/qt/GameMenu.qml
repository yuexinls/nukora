// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// The menu over a running game: Esc, the guide button, or both sticks pressed.
// The game waits while it is open. Left and Right on a state choose the slot.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Nukora
import NukoraStyle

Popup {
    id: menu

    required property Backend backend
    property bool hasLibrary: false
    property bool hasAchievements: false
    property bool fullscreen: false
    property bool wasPaused: false
    property bool leaving: false  // to a dialog: the game goes on waiting (Main.qml resumes it)
    readonly property bool quiet: visible || settling.running  // its pausing and resuming are not news
    signal cheatsRequested()
    signal modsRequested()
    signal achievementsRequested()
    signal settingsRequested()
    signal fullscreenRequested()
    signal leaveRequested()
    readonly property bool racing: backend.race.state !== Race.Idle

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(360, parent ? parent.width - 32 : 360)
    height: Math.min(implicitHeight, parent ? parent.height - 32 : implicitHeight)
    modal: true
    focus: true
    padding: Theme.spaceM

    Timer { id: settling; interval: 300 }
    onAboutToHide: settling.restart()
    onAboutToShow: { settling.restart(); wasPaused = backend.paused; leaving = false; backend.paused = true }
    onOpened: resume.forceActiveFocus(Qt.TabFocusReason)
    onClosed: if (!wasPaused && !leaving && backend.hasGame) backend.paused = false

    component Entry: ItemDelegate {
        property string keys
        id: entry
        property var act: null
        property bool opens: false  // (a dialog)
        Layout.fillWidth: true
        implicitHeight: 38
        onClicked: { const run = act; menu.leaving = opens; menu.close(); if (run) run() }
        contentItem: RowLayout {
            spacing: Theme.spaceM
            Icon { icon: entry.icon.name; size: 17; color: entry.ink }
            Label { Layout.fillWidth: true; text: entry.text; font: entry.font; color: entry.ink; elide: Text.ElideRight }
            Label { text: entry.keys; font.pixelSize: Theme.caption; color: Theme.textDisabled }
        }
    }
    component StateEntry: Entry {
        keys: "◂  " + qsTr("Slot %1").arg(menu.backend.slot) + "  ▸"
        Keys.onLeftPressed: menu.backend.slot = menu.backend.slot > 1 ? menu.backend.slot - 1 : 4
        Keys.onRightPressed: menu.backend.slot = menu.backend.slot < 4 ? menu.backend.slot + 1 : 1
    }

    contentItem: Flickable {
        implicitHeight: entries.implicitHeight
        contentHeight: entries.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ColumnLayout {
            id: entries
            width: parent.width
            spacing: 2
            Heading {
                Layout.fillWidth: true
                Layout.margins: 12
                Layout.topMargin: 8
                text: menu.backend.gameName
                font.pixelSize: Theme.title
                elide: Text.ElideRight
            }
            Entry { id: resume; objectName: "resumeEntry"; focus: true; icon.name: "play"; text: qsTr("Resume"); keys: "Esc"; act: () => { menu.backend.paused = false } }
            Entry { visible: menu.backend.race.state === Race.Running; icon.name: "flag"; text: qsTr("Start the race over"); act: () => menu.backend.race.again() }
            StateEntry { visible: !menu.racing; icon.name: "save"; text: qsTr("Save state"); act: () => menu.backend.saveState() }
            StateEntry { visible: !menu.racing; icon.name: "download"; text: qsTr("Load state"); act: () => menu.backend.loadState() }
            Entry { icon.name: "rotate-cw"; text: qsTr("Reset"); keys: "R"; act: () => menu.backend.reset() }
            Entry { icon.name: "camera"; text: qsTr("Screenshot"); keys: "F12"; act: () => menu.backend.screenshot() }
            MenuSeparator { Layout.fillWidth: true }
            Entry { visible: menu.hasAchievements; icon.name: "trophy"; text: qsTr("Achievements"); opens: true; act: () => menu.achievementsRequested() }
            Entry { visible: menu.hasLibrary && !menu.racing; icon.name: "wand-sparkles"; text: qsTr("Cheats"); opens: true; act: () => menu.cheatsRequested() }
            Entry { visible: menu.hasLibrary && !menu.racing; icon.name: "puzzle"; text: qsTr("Mods"); opens: true; act: () => menu.modsRequested() }
            Entry { icon.name: "settings"; text: qsTr("Settings"); keys: "Ctrl+,"; opens: true; act: () => menu.settingsRequested() }
            Entry { icon.name: menu.fullscreen ? "minimize" : "maximize"; text: menu.fullscreen ? qsTr("Leave fullscreen") : qsTr("Fullscreen"); keys: "F11"; act: () => menu.fullscreenRequested() }
            MenuSeparator { Layout.fillWidth: true }
            Entry { objectName: "leaveEntry"; visible: menu.hasLibrary || menu.racing; icon.name: "library"; text: menu.backend.race.state === Race.Running ? qsTr("Give up the race") : qsTr("Back to the library"); keys: menu.racing ? "" : "Ctrl+L"; act: () => menu.leaveRequested() }
        }
    }
}
