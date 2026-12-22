// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// Nukora's window: the pages (consoles, library, screenshots) or the running
// game's picture under one bar, the menus and dialogs, drag and drop, toasts. Keyboard shortcuts are window-wide; the game keys go to the
// EmulatorView, which keeps the focus. (Only Qt 6.4-era QML is used here.)
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window
import Nukora
import NukoraStyle

ApplicationWindow {
    id: window

    required property Backend backend
    // Optional (the tests run without): the game library and saved settings.
    property Library library: null
    property GameListModel games: null
    property Settings settings: null
    property Metadata metadata: null
    property Achievements achievements: null
    property ScreenshotModel screenshots: null
    property string libraryError: ""
    property bool startFullscreen: false
    property alias integerScale: view.integerScale
    readonly property bool fullscreen: visibility === Window.FullScreen
    readonly property bool browsing: games !== null && library !== null && !backend.hasGame
    property string page: "home"  // "home" (the consoles), "library" or "screenshots"
    property bool showTimer: false  // the run's timer, top right (always shown while recording or replaying)
    property int showController: 0  // what the player presses, on a gamepad: 0 no, 1 an Xbox one, 2 a PlayStation one
    onShowControllerChanged: if (settings) settings.setValue("view/controller", showController)
    readonly property bool racing: backend.race.state !== Race.Idle
    readonly property bool raceRunning: backend.race.state === Race.Running
    onShowTimerChanged: if (settings) settings.setValue("view/timer", showTimer)

    width: games ? 1200 : 768
    height: games ? 780 : 720 + topBar.implicitHeight
    minimumWidth: browsing ? 720 : 256   // (a game's window may be small)
    minimumHeight: browsing ? 540 : 240
    visible: true
    color: browsing ? Theme.background : "black"
    font.family: Theme.uiFont
    font.pixelSize: Theme.body
    title: {
        let t = backend.hasGame ? "Nukora - " + backend.gameName : (!browsing || page === "home" ? "Nukora" : page === "library" ? "Nukora - Library" : "Nukora - Screenshots")
        if (backend.paused) t += " [paused]"
        else if (backend.fastForward) t += " [fast-forward]"
        else if (backend.hasGame && backend.fps > 0) t += " - " + backend.fps.toFixed(1) + " fps"
        return t
    }

    Component.onCompleted: {
        if (settings) {
            width = settings.intValue("window/width", width)
            height = settings.intValue("window/height", height)
            view.integerScale = settings.boolValue("view/integerScale", view.integerScale)
            view.tvShape = settings.boolValue("view/tvShape", false)
            view.smoothPixels = settings.boolValue("view/smooth", false)
            view.tvEffect = settings.intValue("view/tvEffect", 0)
            view.lcdEffect = settings.intValue("view/lcdEffect", 0)
            window.showTimer = settings.boolValue("view/timer", false)
            window.showController = settings.intValue("view/controller", settings.boolValue("view/controller", false) ? 1 : 0)
            backend.race.liveSplit.on = settings.boolValue("race/liveSplit", false)
            if (games) {
                games.sortKey = settings.intValue("library/sort", 0)
                games.showHidden = settings.boolValue("library/showHidden", false)
            }
        }
        if (startFullscreen) visibility = Window.FullScreen
        else if (settings && settings.boolValue("window/maximized", false)) visibility = Window.Maximized
        if (libraryError !== "") { errorDialog.text = libraryError; errorDialog.open() }
        // (Not a Connections handler: Connections has an "enabled" of its own.)
        if (metadata) metadata.enabledChanged.connect(() => {
            if (settings) settings.setValue("library/downloadArt", metadata.enabled)
        })
        refocus()
    }
    onClosing: {
        if (!settings) return
        settings.setValue("window/maximized", visibility === Window.Maximized)
        if (visibility === Window.Windowed) {
            settings.setValue("window/width", width)
            settings.setValue("window/height", height)
        }
        settings.sync()
    }
    onActiveChanged: backend.setWindowActive(active)

    function toggleFullscreen() {
        visibility = fullscreen ? Window.Windowed : Window.FullScreen
    }
    function toast(text) {
        toastLabel.text = text
        toastBox.opacity = 1
        toastTimer.restart()
    }
    function openRace(path, hash, system, title) { raceDialog.show(path, hash, system, title) }
    function openAchievements(hash, title) {
        achievementsDialog.hash = hash
        achievementsDialog.gameTitle = title
        achievementsDialog.open()
    }
    function openMods(hash, title) {
        modsDialog.hash = hash
        modsDialog.gameTitle = title
        modsDialog.open()
    }
    // The focus back where it belongs: the game, or the page shown.
    function refocus() {
        // (A menu's entry may have opened a dialog before the menu itself has closed:
        // the focus is the dialog's then, or keys and gamepads would act on the page behind.)
        if (activePopups > 0) {
            if (!openPopups.some(p => p.activeFocus)) openPopups[0].forceActiveFocus(Qt.TabFocusReason)
            return
        }
        if (!browsing) {
            view.forceActiveFocus()
            if (resumeLater && backend.hasGame) backend.paused = false
            resumeLater = false
        } else if (pageItem) pageItem.focusPage()
    }
    property bool resumeLater: false  // (a dialog opened from the game's menu, which had paused it)
    readonly property var pageItem: page === "home" ? homeLoader.item : page === "library" ? libraryLoader.item : shotsLoader.item
    function showPage(which) { page = which; refocus() }
    function openConsole(id) { page = "library"; libraryLoader.item.show(id) }
    function goBack() {
        if (!browsing) { if (backend.hasGame) view.forceActiveFocus() }
        else if (page === "library" && libraryLoader.item.back()) return
        else if (page !== "home") showPage("home")
        else refocus()
    }
    function leaveGame() {
        if (raceRunning) gameMenu.open()  // (not by a slip of the hand)
        else if (racing) backend.race.leave()
        else if (backend.hasGame && games !== null) backend.closeGame()
    }

    // A checkable entry that follows `on` again after each click (a click
    // would otherwise break the `checked` binding).
    component CheckItem: MenuItem {
        id: check
        property bool on
        signal chosen()
        checkable: true
        checked: on
        onTriggered: { chosen(); checked = Qt.binding(() => check.on) }
    }

    Shortcut { sequences: [StandardKey.Open]; onActivated: openDialog.open() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }
    Shortcut { sequence: "Ctrl+,"; onActivated: settingsDialog.open() }
    Shortcut { sequence: "Ctrl+L"; enabled: backend.hasGame && window.games !== null; onActivated: window.leaveGame() }
    Shortcut { sequences: [StandardKey.Find]; enabled: window.browsing; onActivated: { window.page = "library"; libraryLoader.item.focusSearch() } }
    // The game's keys only while a game runs (in the library, 1-4 or R mean nothing).
    Shortcut { sequence: "F12"; enabled: backend.hasGame; onActivated: backend.screenshot() }
    Shortcut { sequence: "P"; enabled: backend.hasGame; onActivated: backend.paused = !backend.paused }
    Shortcut { sequence: "R"; enabled: backend.hasGame; onActivated: backend.reset() }
    Shortcut { sequence: "F5"; enabled: backend.hasGame && !window.racing; onActivated: backend.saveState() }
    Shortcut { sequence: "F8"; enabled: backend.hasGame && !window.racing; onActivated: backend.loadState() }
    Shortcut { sequence: "1"; enabled: backend.hasGame; onActivated: backend.slot = 1 }
    Shortcut { sequence: "2"; enabled: backend.hasGame; onActivated: backend.slot = 2 }
    Shortcut { sequence: "3"; enabled: backend.hasGame; onActivated: backend.slot = 3 }
    Shortcut { sequence: "4"; enabled: backend.hasGame; onActivated: backend.slot = 4 }
    Shortcut { sequence: "M"; enabled: backend.hasGame; onActivated: backend.muted = !backend.muted }
    Shortcut { sequence: "F11"; onActivated: window.toggleFullscreen() }
    Shortcut { sequence: "Esc"; enabled: view.activeFocus && backend.hasGame; onActivated: if (backend.race.state === Race.Countdown) backend.race.leave(); else gameMenu.open() }  // (elsewhere: UiNavigator)

    // A race's own keys. (Space unless the game's controls use it.)
    readonly property bool raceKeys: raceRunning && view.activeFocus
    Shortcut { sequence: "Space"; autoRepeat: false; enabled: { backend.bindingsRevision; return window.raceKeys && backend.keyUnused("Space") } onActivated: backend.race.split() }
    Shortcut { sequence: "F1"; autoRepeat: false; enabled: window.raceKeys; onActivated: backend.race.split() }
    Shortcut { sequence: "F2"; autoRepeat: false; enabled: window.raceKeys; onActivated: backend.race.undo() }
    Shortcut { sequence: "F3"; autoRepeat: false; enabled: window.raceKeys; onActivated: backend.race.finish() }

    // Without a mouse: arrow keys and gamepads everywhere but in the game.
    UiNavigator {
        id: navigator
        objectName: "navigator"
        window: window
        backend: window.backend
        active: window.backend.uiMode
        readonly property bool free: window.activePopups === 0  // (no dialog or menu over the page)
        onBack: window.goBack()
        onMenu: if (mainMenu.visible) mainMenu.dismiss(); else if (free) window.openMainMenu()
        onStep: (by) => { if (settingsDialog.visible) settingsDialog.step(by); else if (free && window.browsing) window.pageItem.step(by) }
        onStart: if (free && window.browsing) window.pageItem.start()
        onOption: if (free && window.browsing && window.page === "library") window.pageItem.options()
        onFavorite: if (free && window.browsing && window.page === "library") window.pageItem.toggleFavorite()
    }
    Binding { target: window.backend; property: "uiMode"; value: !(window.backend.hasGame && view.activeFocus) }
    readonly property var openPopups: [settingsDialog, raceDialog, raceResult, mainMenu, gameMenu, creditsDialog, aboutDialog, controlsDialog, foldersDialog,
                                         errorDialog, cheatsDialog, modsDialog, achievementsDialog, shotViewer, libraryMenu].filter(p => p.visible === true)
    readonly property int activePopups: openPopups.length
    readonly property var libraryMenu: libraryLoader.item ? libraryLoader.item.contextMenu : ({ visible: false })
    function openMainMenu() { mainMenu.popup(topBar, 8, topBar.height + 2) }

    Menu {
        id: mainMenu
        objectName: "mainMenu"
        onOpened: if (navigator.padUsed) navigator.press(Qt.Key_Down)  // (a gamepad starts on the first entry)
        onClosed: window.refocus()
        Menu {
            title: qsTr("File")
            MenuItem { text: qsTr("Open"); keys: "Ctrl+O"; onTriggered: openDialog.open() }
            MenuItem { text: qsTr("Back to the library"); keys: "Ctrl+L"; enabled: backend.hasGame && window.games !== null; onTriggered: window.leaveGame() }
            MenuSeparator {}
            MenuItem { text: qsTr("Add a game folder"); enabled: window.library !== null; onTriggered: folderDialog.open() }
            MenuItem { text: qsTr("Game folders"); enabled: window.library !== null; onTriggered: foldersDialog.open() }
            MenuItem { text: qsTr("Rescan the library"); enabled: window.library !== null && !window.library.scanning; onTriggered: window.library.rescan() }
            MenuSeparator {}
            MenuItem { text: qsTr("Save screenshot"); keys: "F12"; enabled: backend.hasGame; onTriggered: backend.screenshot() }
            MenuItem { text: qsTr("Settings"); keys: "Ctrl+,"; onTriggered: settingsDialog.open() }
            MenuSeparator {}
            MenuItem { text: qsTr("Quit"); keys: "Ctrl+Q"; onTriggered: Qt.quit() }
        }
        Menu {
            title: qsTr("Emulation")
            MenuItem { text: backend.paused ? qsTr("Resume") : qsTr("Pause"); keys: "P"; enabled: backend.hasGame; onTriggered: backend.paused = !backend.paused }
            MenuItem { text: qsTr("Reset"); keys: "R"; enabled: backend.hasGame; onTriggered: backend.reset() }
            MenuItem { text: qsTr("Fast-forward (hold)"); keys: "Tab"; enabled: false }
            MenuSeparator {}
            MenuItem { text: qsTr("Save state"); keys: "F5"; enabled: backend.hasGame && !window.racing; onTriggered: backend.saveState() }
            MenuItem { text: qsTr("Load state"); keys: "F8"; enabled: backend.hasGame && !window.racing; onTriggered: backend.loadState() }
            MenuSeparator {}
            MenuItem { text: qsTr("Race"); enabled: backend.hasGame && !window.racing; onTriggered: window.openRace(backend.gamePath, backend.gameHash, backend.systemId, backend.gameName) }
            MenuItem { text: qsTr("Start a recording"); enabled: backend.hasGame && backend.movieMode === 0 && !window.racing; onTriggered: backend.recordMovie() }
            MenuItem { text: qsTr("Play a recording"); enabled: backend.hasGame && backend.movieMode === 0 && !window.racing; onTriggered: movieDialog.open() }
            MenuItem {
                text: backend.movieMode === 2 ? qsTr("Stop the replay") : qsTr("Stop the recording")
                enabled: backend.movieMode !== 0 && !window.racing
                onTriggered: backend.stopMovie()
            }
            MenuSeparator {}
            MenuItem { text: qsTr("Cheats"); enabled: backend.hasGame && !window.racing && window.library !== null; onTriggered: cheatsDialog.open() }
            MenuItem { text: qsTr("Mods"); enabled: backend.hasGame && !window.racing && window.library !== null; onTriggered: window.openMods(backend.gameHash, backend.gameName) }
            MenuItem { text: qsTr("Achievements"); enabled: window.achievements !== null; onTriggered: achievementsDialog.open() }
            Menu {
                title: qsTr("State slot")
                CheckItem { text: qsTr("Slot 1"); keys: "1"; on: backend.slot === 1; onChosen: backend.slot = 1 }
                CheckItem { text: qsTr("Slot 2"); keys: "2"; on: backend.slot === 2; onChosen: backend.slot = 2 }
                CheckItem { text: qsTr("Slot 3"); keys: "3"; on: backend.slot === 3; onChosen: backend.slot = 3 }
                CheckItem { text: qsTr("Slot 4"); keys: "4"; on: backend.slot === 4; onChosen: backend.slot = 4 }
            }
        }
        Menu {
            title: qsTr("View")
            MenuItem { text: qsTr("Fullscreen"); keys: "F11"; onTriggered: window.toggleFullscreen() }
            CheckItem { text: qsTr("Integer scaling"); on: view.integerScale; onChosen: view.integerScale = !view.integerScale }
            CheckItem { text: qsTr("TV pixel shape"); on: view.tvShape; onChosen: view.tvShape = !view.tvShape }
            Menu {  // (the look of the running console's kind of screen)
                id: effectMenu
                title: backend.handheld ? qsTr("Handheld screen look") : qsTr("TV look")
                enabled: view.effectsPossible
                readonly property int now: backend.handheld ? view.lcdEffect : view.tvEffect
                function choose(strength) { if (backend.handheld) view.lcdEffect = strength; else view.tvEffect = strength }
                CheckItem { text: qsTr("Off"); on: effectMenu.now === 0; onChosen: effectMenu.choose(0) }
                CheckItem { text: qsTr("Light"); on: effectMenu.now === 1; onChosen: effectMenu.choose(1) }
                CheckItem { text: qsTr("Standard"); on: effectMenu.now === 2; onChosen: effectMenu.choose(2) }
                CheckItem { text: qsTr("Strong"); on: effectMenu.now === 3; onChosen: effectMenu.choose(3) }
            }
            CheckItem { text: qsTr("Mute"); keys: "M"; on: backend.muted; onChosen: backend.muted = !backend.muted }
            CheckItem { text: qsTr("Show the timer"); on: window.showTimer; onChosen: window.showTimer = !window.showTimer }
            Menu {
                title: qsTr("Show the controller")
                CheckItem { text: qsTr("Off"); on: window.showController === 0; onChosen: window.showController = 0 }
                CheckItem { text: qsTr("Xbox"); on: window.showController === 1; onChosen: window.showController = 1 }
                CheckItem { text: qsTr("PlayStation"); on: window.showController === 2; onChosen: window.showController = 2 }
            }
        }
        Menu {
            title: qsTr("Help")
            MenuItem { text: qsTr("Controls"); onTriggered: controlsDialog.open() }
            MenuItem { text: qsTr("Credits"); onTriggered: creditsDialog.open() }
            MenuItem { text: qsTr("About Nukora"); onTriggered: aboutDialog.open() }
        }
    }


    EmulatorView {
        id: view
        objectName: "view"
        anchors.fill: parent
        anchors.topMargin: topBar.visible ? topBar.height : 0
        anchors.rightMargin: racePanel.visible ? racePanel.width : 0
        backend: window.backend
        focus: true
        visible: window.backend.hasGame || window.games === null

        // The run's timer, and what a recording is doing.
        Rectangle {
            objectName: "runTimer"
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: 8
            visible: window.backend.hasGame && !window.racing && (window.showTimer || window.backend.movieMode !== 0)
            width: timerRow.implicitWidth + 16
            height: timerRow.implicitHeight + 8
            radius: Theme.radiusInput
            color: "#c0151116"
            Row {
                id: timerRow
                anchors.centerIn: parent
                spacing: 8
                Label {
                    visible: window.backend.movieMode !== 0
                    color: window.backend.movieMode === 1 ? Theme.danger : Theme.brandAccent
                    font.weight: Font.DemiBold
                    text: window.backend.movieMode === 1 ? qsTr("\u25CF REC")
                                                         : qsTr("\u25B6 REPLAY")
                }
                Label {
                    font.family: Theme.monoFont
                    font.pixelSize: 16
                    text: window.backend.runTime + (window.backend.movieMode === 2 ? " / " + window.backend.movieLength : "")
                }
            }
        }

        ControllerView {
            objectName: "padView"
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 12
            width: Math.max(140, Math.min(260, view.width * 0.24))
            height: implicitHeight
            visible: window.backend.hasGame && window.showController > 0 && !racePanel.visible
            kind: window.showController
            backend: window.backend
        }

        Column {  // the countdown
            anchors.centerIn: parent
            visible: window.backend.race.state === Race.Countdown
            spacing: Theme.spaceS
            Heading {
                objectName: "countdown"
                anchors.horizontalCenter: parent.horizontalCenter
                text: window.backend.race.count
                font.pixelSize: 120
                color: Theme.brandHighlight
            }
            Label { anchors.horizontalCenter: parent.horizontalCenter; text: window.backend.race.waiting ? qsTr("Waiting for you to come back") : qsTr("Esc to cancel"); color: Theme.textSecondary }
        }

        Label {
            anchors.centerIn: parent
            visible: !window.backend.hasGame
            horizontalAlignment: Text.AlignHCenter
            color: Theme.textSecondary
            font.pixelSize: Theme.title
            text: qsTr("Open a game with Ctrl+O,\nor drop one on this window.")
        }
    }

    RacePanel {
        id: racePanel
        objectName: "racePanel"
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: topBar.visible ? topBar.height : 0
        anchors.bottom: parent.bottom
        width: Math.max(180, Math.min(300, window.width * 0.28))
        visible: window.racing && window.width >= 480
        backend: window.backend
        showController: window.showController
    }
    Binding { target: window.backend.race; property: "waiting"; value: window.activePopups > 0 }
    Connections {
        target: window.backend.race.liveSplit
        function onOnChanged() { if (window.settings) window.settings.setValue("race/liveSplit", window.backend.race.liveSplit.on) }
    }
    Connections {
        target: window.backend.race
        function onStateChanged() {
            const s = window.backend.race.state
            if (s === Race.Finished || s === Race.Watched) { gameMenu.close(); raceResult.open() }
            else if (raceResult.visible) raceResult.close()
            if (s === Race.Countdown || s === Race.Running || s === Race.Watching) window.refocus()
        }
    }

    // ---- the pages ----
    component PageLoader: Loader {
        property string name
        anchors.fill: parent
        anchors.topMargin: topBar.height
        anchors.bottomMargin: hints.visible ? hints.height : 0
        visible: window.browsing && window.page === name
        enabled: visible
        opacity: visible ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.normal; easing.type: Theme.easing } }
    }
    PageLoader {
        id: homeLoader
        name: "home"
        active: window.browsing && (window.page === "home" || item !== null)  // (gone while a game runs)
        sourceComponent: HomePage {
            objectName: "homePage"
            games: window.games
            property bool restored: false  // (a list starts at 0, which is not the user's choice)
            Component.onCompleted: {
                if (window.settings) currentIndex = Math.max(0, Math.min(Consoles.list.length - 1, window.settings.intValue("home/console", 0)))
                restored = true
            }
            onOpened: (id) => window.openConsole(id)
            onPlay: (path) => window.backend.openFile(path)
            onAddFolderRequested: folderDialog.open()
            onCurrentIndexChanged: if (restored && window.settings) window.settings.setValue("home/console", currentIndex)
        }
    }
    PageLoader {
        id: libraryLoader
        name: "library"
        active: window.games !== null && window.library !== null
        sourceComponent: LibraryPage {
            objectName: "libraryPage"
            games: window.games
            library: window.library
            metadata: window.metadata
            shots: window.screenshots
            gridView: window.settings ? window.settings.boolValue("library/grid", true) : true
            onGridViewChanged: if (window.settings) window.settings.setValue("library/grid", gridView)
            onPlay: (path) => window.backend.openFile(path)
            onAddFolderRequested: folderDialog.open()
            onManageFoldersRequested: foldersDialog.open()
            onModsRequested: (hash, title) => window.openMods(hash, title)
            onRaceRequested: (path, hash, system, title) => window.openRace(path, hash, system, title)
            onAchievementsRequested: (hash, title) => window.openAchievements(hash, title)
            onScreenshotRequested: (shot) => shotViewer.show(shot)
        }
    }
    PageLoader {
        id: shotsLoader
        name: "screenshots"
        active: window.screenshots !== null && window.browsing && window.page === "screenshots"
        sourceComponent: ScreenshotsPage {
            objectName: "screenshotsPage"
            shots: window.screenshots
            onScreenshotRequested: (shot) => shotViewer.show(shot)
        }
    }

    TopBar {
        id: topBar
        objectName: "topBar"
        width: parent.width
        visible: !(window.fullscreen && window.backend.hasGame)
        backend: window.backend
        page: window.page
        hasLibrary: window.games !== null && window.library !== null
        hasScreenshots: window.screenshots !== null
        fullscreen: window.fullscreen
        onMenuRequested: window.openMainMenu()
        onPageRequested: (page) => window.showPage(page)
        onGameMenuRequested: gameMenu.open()
        onLeaveRequested: window.leaveGame()
        onSettingsRequested: settingsDialog.open()
        onFullscreenRequested: window.toggleFullscreen()
    }
    HintBar {
        id: hints
        width: parent.width
        anchors.bottom: parent.bottom
        visible: window.browsing && navigator.padUsed
        hints: {
            const list = [{ button: "south", text: qsTr("Select") }]
            if (window.page !== "home") list.push({ button: "east", text: qsTr("Back") })
            if (window.page === "library") {
                list.push({ button: "west", text: qsTr("Favorite") }, { button: "north", text: qsTr("Options") },
                          { button: "Start", text: qsTr("Play") })
            } else if (window.page === "home" && window.browsing && window.games.lastGame.hash) list.push({ button: "Start", text: qsTr("Continue") })
            if (window.page !== "screenshots") list.push({ button: "L  R", text: qsTr("Console") })
            list.push({ button: "Select", text: qsTr("Menu") })
            return list
        }
    }

    Connections {
        target: window.backend
        function onGameChanged() { window.refocus() }
        function onMutedChanged() { if (window.settings) window.settings.setValue("audio/mute", window.backend.muted) }
        function onSlotChanged() { if (window.settings) window.settings.setValue("states/slot", window.backend.slot) }
        function onVolumeChanged() { if (window.settings) window.settings.setValue("audio/volume", window.backend.volume) }
        function onNoSpriteLimitChanged() { if (window.settings) window.settings.setValue("video/noSpriteLimit", window.backend.noSpriteLimit) }
        function onGbPaletteChanged() { if (window.settings) window.settings.setValue("gb/palette", window.backend.gbPalette) }
        function onGbGhostingChanged() { if (window.settings) window.settings.setValue("gb/ghosting", window.backend.gbGhosting) }
        function onGbBootRomChanged() { if (window.settings) window.settings.setValue("gb/bootRom", window.backend.gbBootRom) }
        function onGbColorCorrectionChanged() { if (window.settings) window.settings.setValue("gb/colorCorrection", window.backend.gbColorCorrection) }
        function onGbHardwareClicksChanged() { if (window.settings) window.settings.setValue("gb/hardwareClicks", window.backend.gbHardwareClicks) }
        function onGbColorizeChanged() { if (window.settings) window.settings.setValue("gb/colorize", window.backend.gbColorize) }
        function onGbSuperChanged() { if (window.settings) window.settings.setValue("gb/super", window.backend.gbSuper) }
        function onGbSuperDualChanged() { if (window.settings) window.settings.setValue("gb/superDual", window.backend.gbSuperDual) }
        function onGbSuperProgramChanged() { if (window.settings) window.settings.setValue("gb/superProgram", window.backend.gbSuperProgram) }
        function onGbSuperAllChanged() { if (window.settings) window.settings.setValue("gb/superAll", window.backend.gbSuperAll) }
        function onScreenshotsAsShownChanged() { if (window.settings) window.settings.setValue("video/screenshotsAsShown", window.backend.screenshotsAsShown) }
        function onBindingsChanged() { if (window.settings) window.settings.setValue("input/bindings", window.backend.bindingsText()) }
    }
    Connections {
        target: view
        function onIntegerScaleChanged() { if (window.settings) window.settings.setValue("view/integerScale", view.integerScale) }
        function onTvShapeChanged() { if (window.settings) window.settings.setValue("view/tvShape", view.tvShape) }
        function onTvEffectChanged() { if (window.settings) window.settings.setValue("view/tvEffect", view.tvEffect) }
        function onLcdEffectChanged() { if (window.settings) window.settings.setValue("view/lcdEffect", view.lcdEffect) }
        function onSmoothPixelsChanged() { if (window.settings) window.settings.setValue("view/smooth", view.smoothPixels) }
    }
    Connections {
        target: window.games
        ignoreUnknownSignals: true
        function onViewChanged() {
            if (!window.settings) return
            window.settings.setValue("library/sort", window.games.sortKey)
            window.settings.setValue("library/showHidden", window.games.showHidden)
        }
    }

    DropArea {
        anchors.fill: parent
        onEntered: (drag) => { if (drag.hasUrls) drag.accept(Qt.CopyAction) }
        onDropped: (drop) => {
            if (drop.hasUrls && drop.urls.length > 0) {
                drop.accept(Qt.CopyAction)
                backend.openUrl(drop.urls[0])
                window.requestActivate()
                window.refocus()
            }
        }
    }

    Rectangle {
        id: toastBox
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: hints.visible ? hints.height + 16 : 16
        width: Math.min(toastLabel.implicitWidth + 32, parent.width - 32)
        height: toastLabel.implicitHeight + 18
        radius: Theme.radiusButton
        color: Theme.elevated
        border.color: Theme.border
        z: 5
        opacity: 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Theme.slow } }
        Label { id: toastLabel; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 24); elide: Text.ElideRight; font.pixelSize: Theme.small; font.weight: Font.Medium }
        Timer { id: toastTimer; interval: 2000; onTriggered: toastBox.opacity = 0 }
    }

    Connections {
        target: window.backend
        function onMessage(text) {  // (not the pausing that the game's menu does itself)
            if (!(gameMenu.quiet && /^(Paused|Resumed|Slot \d)$/.test(text))) window.toast(text)
        }
        function onMenuWanted() {
            if (!view.activeFocus || !window.backend.hasGame) return
            if (window.backend.race.state === Race.Countdown) window.backend.race.leave()
            else gameMenu.open()
        }
        function onError(text) { errorDialog.text = text; errorDialog.open() }
    }

    FileDialog {
        id: openDialog
        title: qsTr("Open a game")
        nameFilters: backend.nameFilters
        onAccepted: { backend.openUrl(selectedFile); window.refocus() }
        onRejected: window.refocus()
    }

    FileDialog {
        id: movieDialog
        title: qsTr("Play a recording")
        nameFilters: [qsTr("Nukora recordings (*.nkr)"), qsTr("All files (*)")]
        currentFolder: backend.recordingsFolder
        onAccepted: { backend.playMovie(selectedFile); window.refocus() }
        onRejected: window.refocus()
    }

    SettingsDialog {
        id: settingsDialog
        objectName: "settingsDialog"
        backend: window.backend
        view: view
        shell: window
        metadata: window.metadata
        achievements: window.achievements
        anchors.centerIn: parent
        width: Math.min(window.width - 40, 900)
        height: Math.min(window.height - 40, 640)
        onClosed: window.refocus()
    }

    Loader {  // (needs a library)
        id: cheatsLoader
        active: window.library !== null
        sourceComponent: CheatsDialog {
            objectName: "cheatsDialog"
            backend: window.backend
            library: window.library
            parent: Overlay.overlay
            anchors.centerIn: parent
            width: Math.min(window.width - 40, 620)
            height: Math.min(window.height - 40, 520)
            onClosed: window.refocus()
        }
    }
    readonly property var cheatsDialog: cheatsLoader.item ? cheatsLoader.item : ({ open: function() {} })
    Loader {
        id: modsLoader
        active: window.library !== null
        sourceComponent: ModsDialog {
            backend: window.backend
            library: window.library
            parent: Overlay.overlay
            anchors.centerIn: parent
            width: Math.min(window.width - 40, 620)
            height: Math.min(window.height - 40, 480)
            onClosed: window.refocus()
        }
    }
    readonly property var modsDialog: modsLoader.item ? modsLoader.item : ({ open: function() {} })

    Loader {
        id: achievementsLoader
        active: window.achievements !== null
        sourceComponent: AchievementsDialog {
            objectName: "achievementsDialog"
            achievements: window.achievements
            library: window.library
            backend: window.backend
            parent: Overlay.overlay
            anchors.centerIn: parent
            width: Math.min(window.width - 40, 620)
            height: Math.min(window.height - 40, 560)
            onSignInRequested: settingsDialog.openPage(5)
            onClosed: window.refocus()
        }
    }
    readonly property var achievementsDialog: achievementsLoader.item ? achievementsLoader.item
        : ({ open: function() {}, hash: "", gameTitle: "" })
    Connections {
        target: window.achievements
        ignoreUnknownSignals: true
        function onMessage(text) { window.toast(text) }
        function onUnlocked(title, description, points, badge) {
            achievementCard.show(title, description, points, window.library ? window.library.localBadge(badge) : badge)
        }
    }
    AchievementCard {
        id: achievementCard
        objectName: "achievementCardHost"
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 16
        width: Math.min(360, window.width - 32)
        z: 10
    }

    FolderDialog {
        id: folderDialog
        title: qsTr("Add a folder with games")
        onAccepted: { if (window.library) window.library.addFolderUrl(selectedFolder); window.refocus() }
        onRejected: window.refocus()
    }

    Dialog {
        id: foldersDialog
        title: qsTr("Game folders")
        anchors.centerIn: parent
        modal: true
        width: Math.min(window.width - 40, 560)
        onClosed: window.refocus()
        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Repeater {
                model: window.library ? window.library.folders : []
                delegate: RowLayout {
                    required property string modelData
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: window.library.displayPath(parent.modelData)
                        elide: Text.ElideMiddle
                    }
                    ToolButton { icon.name: "trash-2"; onClicked: window.library.removeFolder(parent.modelData) }
                }
            }
            Label {
                visible: !window.library || window.library.folders.length === 0
                color: Theme.textSecondary
                text: qsTr("No folders yet")
            }
            Button { icon.name: "plus"; text: qsTr("Add a folder"); onClicked: folderDialog.open() }
        }
    }

    Dialog {
        id: errorDialog
        objectName: "errorDialog"
        property alias text: errorText.text
        title: qsTr("Something went wrong")
        anchors.centerIn: parent
        modal: true
        width: Math.min(window.width - 40, 440)
        standardButtons: Dialog.Ok
        onClosed: window.refocus()
        Label { id: errorText; width: parent.width; wrapMode: Text.WordWrap; color: Theme.textSecondary }
    }

    Dialog {
        id: controlsDialog
        title: qsTr("Controls")
        anchors.centerIn: parent
        modal: true
        onClosed: window.refocus()
        Grid {
            columns: 3
            columnSpacing: Theme.spaceXl
            rowSpacing: Theme.spaceS
            Repeater {
                model: [
                    qsTr("Button"), qsTr("Keyboard"), qsTr("Gamepad"),
                    qsTr("D-pad"), qsTr("Arrows or WASD"), qsTr("D-pad or left stick"),
                    qsTr("A"), "X", qsTr("East (B on Xbox)"),
                    qsTr("B"), "Z", qsTr("South (A on Xbox)"),
                    qsTr("X (SNES; NES: A)"), "V", qsTr("North (Y on Xbox)"),
                    qsTr("Y (SNES; NES: B)"), "C", qsTr("West (X on Xbox)"),
                    qsTr("L, R (SNES)"), "Q, E", qsTr("Shoulder buttons"),
                    qsTr("Start"), qsTr("Enter"), qsTr("Start"),
                    qsTr("Select"), qsTr("Right Shift"), qsTr("Back"),
                    qsTr("Race: next part"), "Space, F1", qsTr("Right stick click"),
                    qsTr("Race: undo, finish"), "F2, F3", "",
                    qsTr("Game menu"), "Esc", qsTr("Guide, or both sticks pressed")
                ]
                Label { text: modelData; font.weight: index < 3 ? Font.DemiBold : Font.Normal; color: index % 3 === 0 || index < 3 ? Theme.text : Theme.textSecondary }
            }
        }
    }

    RaceDialog {
        id: raceDialog
        objectName: "raceDialog"
        backend: window.backend
        settings: window.settings
        anchors.centerIn: parent
        width: Math.min(window.width - 40, 640)
        height: Math.min(window.height - 40, 700)
        onClosed: window.refocus()
    }
    RaceResult {
        id: raceResult
        objectName: "raceResult"
        backend: window.backend
        anchors.centerIn: parent
    }

    ScreenshotViewer {
        id: shotViewer
        objectName: "screenshotViewer"
        shots: window.screenshots
        onClosed: window.refocus()
    }

    GameMenu {
        id: gameMenu
        objectName: "pauseMenu"
        backend: window.backend
        hasLibrary: window.games !== null && window.library !== null
        hasAchievements: window.achievements !== null
        fullscreen: window.fullscreen
        onClosed: if (!leaving) window.refocus(); else window.resumeLater = !wasPaused
        onCheatsRequested: cheatsDialog.open()
        onModsRequested: window.openMods(window.backend.gameHash, window.backend.gameName)
        onAchievementsRequested: achievementsDialog.open()
        onSettingsRequested: settingsDialog.open()
        onFullscreenRequested: window.toggleFullscreen()
        onLeaveRequested: if (window.racing) window.backend.race.leave(false); else window.leaveGame()
    }

    CreditsDialog {
        id: creditsDialog
        objectName: "creditsDialog"
        anchors.centerIn: parent
        width: Math.min(window.width - 40, 560)
        onClosed: window.refocus()
    }

    Dialog {
        id: aboutDialog
        title: qsTr("About Nukora")
        anchors.centerIn: parent
        modal: true
        onClosed: window.refocus()
        Label {
            lineHeight: 1.2
            color: Theme.textSecondary
            text: qsTr("Nukora - an accuracy-first emulator for Nintendo consoles.\n" +
                       "Licensed under the Mozilla Public License 2.0.\n\n" +
                       "Thank you for being part of Nukora! 🩷")
        }
    }
}
