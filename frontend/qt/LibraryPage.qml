// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// The library: a sidebar (all games, favorites, recently played, then each
// console), the games as covers or as a list with search, sorting and a
// filter, and a page for the game chosen. A click or Enter opens a game's
// page; its play button, a double-click or Start plays; right-click for more.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Nukora
import NukoraStyle

FocusScope {
    id: page

    required property GameListModel games
    required property Library library
    property Metadata metadata: null
    property ScreenshotModel shots: null
    property bool gridView: true
    // The game whose page is open ("" = the overview), and the one selected.
    property string openHash: ""
    property string currentHash: ""
    readonly property bool showsGame: openHash !== ""
    readonly property Item view: gridView ? grid : list
    readonly property Menu contextMenu: gameMenu
    signal play(string path)
    signal addFolderRequested()
    signal manageFoldersRequested()
    signal raceRequested(string path, string hash, string system, string title)
    signal modsRequested(string hash, string title)
    signal achievementsRequested(string hash, string title)
    signal screenshotRequested(var shot)

    readonly property var collections: [
        { id: "", name: qsTr("All games"), icon: "library" },
        { id: "favorites", name: qsTr("Favorites"), icon: "heart" },
        { id: "recent", name: qsTr("Recently played"), icon: "clock" }
    ].concat(Consoles.ready)
    readonly property var collection: collections.find(c => c.id === games.collection) || collections[0]

    function focusPage() { if (showsGame) details.focusPlay(); else view.forceActiveFocus() }
    function focusSearch() { openHash = ""; search.forceActiveFocus(); search.selectAll() }
    function show(id) {
        openHash = ""
        games.search = ""
        games.collection = id
        select(0)
        focusPage()
    }
    function step(by) {
        const at = collections.findIndex(c => c.id === games.collection)
        show(collections[Math.max(0, Math.min(collections.length - 1, at + by))].id)
    }
    // Back one level; false at the top.
    function back() {
        if (!showsGame) return false
        openHash = ""
        focusPage()
        return true
    }
    function select(row) {
        grid.currentIndex = list.currentIndex = Math.min(row, games.count - 1)
        currentHash = row >= 0 && row < games.count ? games.get(row).hash : ""
    }
    function openGame(hash) { openHash = hash; if (hash !== "") details.focusPlay() }
    // The page opens at once; a second click right after (a double-click) plays.
    function openByClick(hash) { openGame(hash); soon.restart() }
    function start() { const g = games.game(showsGame ? openHash : currentHash); if (g.path) play(g.path) }
    function toggleFavorite() {
        const g = games.game(showsGame ? openHash : currentHash)
        if (g.hash) library.setFavorite(g.hash, !g.favorite)
    }
    function options() {  // the selected game's menu, beside it
        const g = games.game(showsGame ? openHash : currentHash)
        if (!g.hash) return
        menuGame = g
        const at = showsGame ? details : view.currentItem
        if (at) gameMenu.popup(at, Math.min(at.width, 260) / 2, Math.min(at.height, 200) / 2)
    }
    function menuFor(hash) { menuGame = games.game(hash); gameMenu.popup() }
    property var menuGame: ({})

    Connections {  // another order or selection: the same game stays selected, or the first one is
        target: page.games
        function onModelReset() {
            page.select(Math.max(0, page.games.indexOf(page.currentHash)))
            if (page.openHash !== "" && !page.games.game(page.openHash).hash) page.openHash = ""
        }
    }
    Component.onCompleted: select(0)

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ---- the sidebar ----
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: page.width > 1000 ? 236 : 204
            color: Theme.surface
            Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.borderSubtle }

            component SideItem: ItemDelegate {
                id: side
                property int number: -1
                property string note
                property string picture  // (instead of an icon)
                Layout.fillWidth: true
                implicitHeight: 36
                contentItem: RowLayout {
                    spacing: side.spacing
                    Image {
                        visible: side.picture !== ""
                        Layout.leftMargin: -3
                        Layout.rightMargin: -4
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 24
                        source: side.picture
                        sourceSize: Qt.size(24 * Screen.devicePixelRatio, 24 * Screen.devicePixelRatio)
                        opacity: side.enabled ? 1 : 0.45
                    }
                    Icon {
                        visible: side.picture === ""
                        icon: side.icon.name
                        size: 17
                        color: side.highlighted ? Theme.brandHighlight : side.ink
                    }
                    Label { Layout.fillWidth: true; text: side.text; font: side.font; color: side.ink; elide: Text.ElideRight }
                    Label {
                        text: side.note !== "" ? side.note : side.number > 0 ? side.number : ""
                        font.pixelSize: Theme.caption
                        color: Theme.textDisabled
                    }
                }
            }
            component SideTitle: Label {
                Layout.leftMargin: 12
                Layout.topMargin: Theme.spaceL
                Layout.bottomMargin: 4
                font.pixelSize: Theme.caption
                font.weight: Font.DemiBold
                color: Theme.textDisabled
            }

            Flickable {
                anchors.fill: parent
                anchors.margins: Theme.spaceM
                anchors.bottomMargin: tools.height + Theme.spaceM
                contentHeight: sections.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ColumnLayout {
                    id: sections
                    width: parent.width
                    spacing: 2
                    Repeater {
                        model: page.collections.slice(0, 3)
                        delegate: SideItem {
                            required property var modelData
                            text: modelData.name
                            icon.name: modelData.icon
                            number: page.games.counts[modelData.id] || 0
                            highlighted: page.games.collection === modelData.id
                            onClicked: page.show(modelData.id)
                        }
                    }
                    SideTitle { text: qsTr("Consoles") }
                    Repeater {
                        model: Consoles.list
                        delegate: SideItem {
                            required property var modelData
                            objectName: "side-" + modelData.id
                            enabled: modelData.ready
                            text: modelData.id === "nes" ? modelData.label : modelData.name
                            picture: modelData.small
                            number: page.games.counts[modelData.id] || 0
                            note: modelData.ready ? "" : qsTr("Soon")
                            highlighted: page.games.collection === modelData.id
                            onClicked: page.show(modelData.id)
                        }
                    }
                }
            }
            RowLayout {
                id: tools
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: Theme.spaceM
                ToolButton {
                    icon.name: "folder"
                    text: qsTr("Folders")
                    onClicked: page.manageFoldersRequested()
                }
                Item { Layout.fillWidth: true }
                BusyIndicator {
                    readonly property bool busy: page.library.scanning || (page.metadata !== null && page.metadata.busy)
                    running: busy
                    visible: busy
                }
                ToolButton {
                    icon.name: "refresh-cw"
                    visible: !page.library.scanning
                    enabled: page.library.folders.length > 0
                    onClicked: page.library.rescan()
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Look for new games")
                }
            }
        }

        // ---- the games ----
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.fill: parent
                visible: !page.showsGame
                spacing: 0

                RowLayout {
                    Layout.fillWidth: true
                    Layout.margins: Theme.spaceXl
                    Layout.bottomMargin: Theme.spaceM
                    spacing: Theme.spaceM
                    Heading {
                        objectName: "collectionTitle"
                        text: page.collection.name
                        font.pixelSize: page.width > 1000 ? 24 : Theme.heading
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Label {
                        text: page.games.count === 1 ? qsTr("1 game") : qsTr("%1 games").arg(page.games.count)
                        color: Theme.textSecondary
                        font.pixelSize: Theme.small
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.spaceXl
                    Layout.rightMargin: Theme.spaceXl
                    Layout.bottomMargin: Theme.spaceM
                    spacing: Theme.spaceS
                    TextField {
                        id: search
                        objectName: "search"
                        Layout.fillWidth: true
                        Layout.maximumWidth: 340
                        iconName: "search"
                        placeholderText: qsTr("Search (Ctrl+F)")
                        text: page.games.search
                        onTextEdited: page.games.search = text
                        Keys.onDownPressed: page.view.forceActiveFocus()
                        Keys.onReturnPressed: page.view.forceActiveFocus()
                        Keys.onEscapePressed: { page.games.search = ""; page.view.forceActiveFocus() }
                    }
                    Item { Layout.fillWidth: true }
                    ComboBox {
                        objectName: "filterChoice"
                        implicitWidth: page.width > 1000 ? 168 : 120
                        model: [qsTr("All"), qsTr("Played"), qsTr("Not played"), qsTr("With achievements")]
                        currentIndex: page.games.filter
                        onActivated: (index) => page.games.filter = index
                    }
                    ComboBox {
                        objectName: "sortChoice"
                        implicitWidth: page.width > 1000 ? 160 : 128
                        enabled: page.games.collection !== "recent"  // (always the latest first)
                        model: [qsTr("Name"), qsTr("Last played"), qsTr("Time played"), qsTr("Recently added")]
                        currentIndex: enabled ? page.games.sortKey : 1
                        onActivated: (index) => page.games.sortKey = index
                    }
                    ToolButton {
                        objectName: "gridButton"
                        icon.name: "layout-grid"
                        checked: page.gridView
                        onClicked: page.gridView = true
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Covers")
                    }
                    ToolButton {
                        objectName: "listButton"
                        icon.name: "list"
                        checked: !page.gridView
                        onClicked: page.gridView = false
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("List")
                    }
                    ToolButton {
                        visible: page.games.hiddenCount > 0
                        icon.name: "eye-off"
                        checked: page.games.showHidden
                        onClicked: page.games.showHidden = !page.games.showHidden
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Show hidden games (%1)").arg(page.games.hiddenCount)
                    }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    GridView {
                        id: grid
                        objectName: "gameGrid"
                        // The covers' shape follows the console; a mixed grid is square.
                        readonly property real cover: page.collection.cover || 1.0
                        readonly property real wanted: cover > 1.2 ? 216 : cover < 0.9 ? 156 : 172
                        anchors.fill: parent
                        anchors.leftMargin: Theme.spaceXl - 8
                        anchors.rightMargin: Theme.spaceXl - 8
                        visible: page.gridView
                        focus: visible
                        activeFocusOnTab: true
                        clip: true
                        model: visible ? page.games : null
                        cellWidth: Math.floor(width / Math.max(2, Math.floor(width / wanted)))
                        cellHeight: Math.round((cellWidth - 32) / cover) + 32 + 46
                        bottomMargin: Theme.spaceL
                        keyNavigationEnabled: false  // (jump(): a GridView's own Left wraps to the row above)
                        highlightMoveDuration: 0
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar {}
                        onModelChanged: page.select(Math.max(0, page.games.indexOf(page.currentHash)))
                        onCurrentIndexChanged: if (visible && activeFocus) page.currentHash = page.games.get(currentIndex).hash || ""
                        Keys.onReturnPressed: page.openGame(page.currentHash)
                        Keys.onEnterPressed: page.openGame(page.currentHash)
                        Keys.onPressed: (event) => page.jump(event, grid)

                        delegate: Item {
                            id: tile
                            required property int index
                            required property string hash
                            required property string title
                            required property string systemName
                            required property string path
                            required property string lastPlayedText
                            required property string snapshot
                            required property string boxart
                            required property bool favorite
                            required property bool hidden
                            required property double lastPlayed
                            readonly property bool selected: GridView.isCurrentItem
                            width: grid.cellWidth
                            height: grid.cellHeight

                            Rectangle {
                                anchors.fill: parent
                                anchors.margins: 6
                                radius: Theme.radiusCard
                                color: over.hovered || tile.selected ? Theme.elevated : Theme.surface
                                Behavior on color { ColorAnimation { duration: Theme.fast } }
                                border.width: tile.selected && grid.activeFocus ? 2 : 1
                                border.color: !tile.selected ? Theme.borderSubtle : grid.activeFocus ? Theme.brandHighlight : Theme.border

                                GameCover {
                                    id: cover
                                    anchors.top: parent.top
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: names.top
                                    anchors.margins: 10
                                    anchors.bottomMargin: 8
                                    boxart: tile.boxart
                                    snapshot: tile.snapshot
                                    title: tile.title
                                    opacity: tile.hidden ? 0.4 : 1
                                }
                                Column {
                                    id: names
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    anchors.margins: 10
                                    spacing: 2
                                    Label {
                                        width: parent.width - (tile.favorite ? 18 : 0)
                                        text: tile.title
                                        font.pixelSize: Theme.small
                                        font.weight: Font.DemiBold
                                        elide: Text.ElideRight
                                    }
                                    Label {
                                        width: parent.width - (tile.favorite ? 18 : 0)
                                        text: page.games.collection === "" || page.games.collection === "favorites" ? tile.systemName
                                              : tile.lastPlayed > 0 ? tile.lastPlayedText : qsTr("Not played yet")
                                        font.pixelSize: Theme.caption
                                        color: Theme.textSecondary
                                        elide: Text.ElideRight
                                    }
                                }
                                Icon {
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    anchors.margins: 11
                                    visible: tile.favorite
                                    icon: "heart-filled"
                                    size: 14
                                    color: Theme.brand
                                }
                            }
                            GameMouse { id: over; anchors.fill: parent; page_: page; index: tile.index; hash: tile.hash; path: tile.path }
                        }
                    }

                    ListView {
                        id: list
                        objectName: "gameList"
                        anchors.fill: parent
                        anchors.leftMargin: Theme.spaceXl - 8
                        anchors.rightMargin: Theme.spaceXl - 8
                        visible: !page.gridView
                        focus: visible
                        activeFocusOnTab: true
                        clip: true
                        model: visible ? page.games : null
                        spacing: 2
                        bottomMargin: Theme.spaceL
                        keyNavigationEnabled: false
                        highlightMoveDuration: 0
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar {}
                        onModelChanged: page.select(Math.max(0, page.games.indexOf(page.currentHash)))
                        onCurrentIndexChanged: if (visible && activeFocus) page.currentHash = page.games.get(currentIndex).hash || ""
                        Keys.onReturnPressed: page.openGame(page.currentHash)
                        Keys.onEnterPressed: page.openGame(page.currentHash)
                        Keys.onPressed: (event) => page.jump(event, list)

                        delegate: Item {
                            id: row
                            required property int index
                            required property string hash
                            required property string title
                            required property var tags
                            required property string systemName
                            required property string path
                            required property string playedText
                            required property string lastPlayedText
                            required property string snapshot
                            required property string boxart
                            required property bool favorite
                            required property bool hidden
                            required property int achTotal
                            required property int achUnlocked
                            readonly property bool selected: ListView.isCurrentItem
                            width: ListView.view.width
                            height: 60

                            Rectangle {
                                anchors.fill: parent
                                anchors.leftMargin: 6
                                anchors.rightMargin: 6
                                radius: Theme.radiusButton
                                color: row.selected ? Theme.elevated : over.hovered ? Theme.surface : "transparent"
                                border.width: row.selected && list.activeFocus ? 2 : 0
                                border.color: Theme.brandHighlight
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: Theme.spaceL
                                    spacing: Theme.spaceM
                                    GameCover {
                                        Layout.preferredWidth: 48
                                        Layout.preferredHeight: 46
                                        boxart: row.boxart
                                        snapshot: row.snapshot
                                        opacity: row.hidden ? 0.4 : 1
                                    }
                                    Column {
                                        Layout.fillWidth: true
                                        spacing: 3
                                        Label { width: parent.width; text: row.title; font.weight: Font.DemiBold; elide: Text.ElideRight }
                                        Label {
                                            width: parent.width
                                            text: [row.systemName].concat(row.tags).join("  ·  ")
                                            font.pixelSize: Theme.caption
                                            color: Theme.textSecondary
                                            elide: Text.ElideRight
                                        }
                                    }
                                    Icon { visible: row.favorite; icon: "heart-filled"; size: 14; color: Theme.brand }
                                    Label {
                                        visible: page.width > 1080
                                        Layout.preferredWidth: 80
                                        text: row.achTotal > 0 ? row.achUnlocked + " / " + row.achTotal : ""
                                        font.pixelSize: Theme.small
                                        color: Theme.textSecondary
                                        horizontalAlignment: Text.AlignRight
                                    }
                                    Label { Layout.preferredWidth: 104; text: row.playedText; font.pixelSize: Theme.small; color: Theme.textSecondary; elide: Text.ElideRight }
                                    Label {
                                        visible: page.width > 860
                                        Layout.preferredWidth: 92
                                        text: row.lastPlayedText === "Never" ? "" : row.lastPlayedText
                                        font.pixelSize: Theme.small
                                        color: Theme.textSecondary
                                    }
                                }
                            }
                            GameMouse { id: over; anchors.fill: parent; page_: page; index: row.index; hash: row.hash; path: row.path }
                        }
                    }

                    // Nothing here: why, and what to do.
                    Column {
                        anchors.centerIn: parent
                        width: Math.min(parent.width - 48, 360)
                        visible: page.games.count === 0
                        spacing: Theme.spaceM
                        readonly property bool narrowed: page.games.search !== "" || page.games.filter !== 0
                        readonly property bool empty: page.games.total === 0
                        Icon {
                            anchors.horizontalCenter: parent.horizontalCenter
                            icon: parent.narrowed ? "search" : page.games.collection === "favorites" ? "heart" : "gamepad-2"
                            size: 36
                            color: Theme.textDisabled
                        }
                        Heading {
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            font.pixelSize: Theme.title
                            text: page.library.scanning ? qsTr("Looking for games")
                                  : parent.empty && page.library.folders.length > 0 ? qsTr("No games found in your folders")
                                  : parent.empty ? qsTr("Add a folder with your games")
                                  : parent.narrowed ? qsTr("No games match")
                                  : page.games.collection === "favorites" ? qsTr("No favorites yet")
                                  : page.games.collection === "recent" ? qsTr("Nothing played yet")
                                  : qsTr("No %1 games yet").arg(page.collection.name)
                        }
                        Button {
                            anchors.horizontalCenter: parent.horizontalCenter
                            readonly property bool clears: parent.narrowed && !parent.empty
                            visible: clears || (!page.library.scanning && page.games.collection !== "favorites" && page.games.collection !== "recent")
                            text: clears ? qsTr("Clear search and filter") : qsTr("Add a folder")
                            highlighted: parent.empty
                            onClicked: {
                                if (clears) { page.games.search = ""; page.games.filter = 0 }
                                else page.addFolderRequested()
                            }
                        }
                    }
                }
            }

            GameDetails {
                id: details
                objectName: "gameDetails"
                anchors.fill: parent
                visible: page.showsGame
                games: page.games
                library: page.library
                shots: page.shots
                hash: page.openHash
                backText: page.collection.name
                onBackRequested: page.back()
                onPlay: (path) => page.play(path)
                onOptionsRequested: (button) => { page.menuGame = page.games.game(page.openHash); gameMenu.popup(button, 0, button.height + 4) }
                onModsRequested: page.modsRequested(hash, game.title)
                onRaceRequested: page.raceRequested(game.path, hash, game.system, game.title)
                onAchievementsRequested: page.achievementsRequested(hash, game.title)
                onScreenshotRequested: (shot) => page.screenshotRequested(shot)
            }
            MouseArea {
                id: second
                objectName: "secondClick"
                anchors.fill: parent
                enabled: soon.running
                onPressed: { soon.stop(); page.start() }
            }
            Timer { id: soon; interval: 350 }
        }
    }

    // Moving with the keys. At an edge the key is not used: UiNavigator then
    // leaves the view in that direction.
    function jump(event, view) {
        const columns = view === grid ? Math.floor(grid.width / grid.cellWidth) : 1
        const rows = Math.max(1, Math.floor(view.height / (view === grid ? grid.cellHeight : 62)))
        const at = view.currentIndex, last = view.count - 1
        let to = -1
        switch (event.key) {
        case Qt.Key_Home: to = 0; break
        case Qt.Key_End: to = last; break
        case Qt.Key_PageUp: to = Math.max(0, at - rows * columns); break
        case Qt.Key_PageDown: to = Math.min(last, at + rows * columns); break
        case Qt.Key_Left: if (at % columns > 0) to = at - 1; break
        case Qt.Key_Right: if (at % columns < columns - 1 && at < last) to = at + 1; break
        case Qt.Key_Up: to = at - columns; break
        case Qt.Key_Down: if (Math.floor(at / columns) < Math.floor(last / columns)) to = Math.min(last, at + columns); break
        }
        if (to < 0 || last < 0) { event.accepted = false; return }
        view.currentIndex = to
        event.accepted = true
    }

    Menu {
        id: gameMenu
        objectName: "gameMenu"
        MenuItem { text: qsTr("Play"); onTriggered: page.play(page.menuGame.path) }
        MenuItem { text: qsTr("Open its page"); enabled: !page.showsGame; onTriggered: page.openGame(page.menuGame.hash) }
        MenuSeparator {}
        MenuItem {
            text: page.menuGame.favorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
            onTriggered: page.library.setFavorite(page.menuGame.hash, !page.menuGame.favorite)
        }
        MenuItem {
            text: page.menuGame.hidden ? qsTr("Show in the library") : qsTr("Hide from the library")
            onTriggered: page.library.setHidden(page.menuGame.hash, !page.menuGame.hidden)
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Achievements")
            enabled: (page.menuGame.achTotal || 0) > 0
            onTriggered: page.achievementsRequested(page.menuGame.hash, page.menuGame.title)
        }
        MenuItem { text: qsTr("Race"); onTriggered: page.raceRequested(page.menuGame.path, page.menuGame.hash, page.menuGame.system, page.menuGame.title) }
        MenuItem { text: qsTr("Mods"); onTriggered: page.modsRequested(page.menuGame.hash, page.menuGame.title) }
        MenuItem { text: qsTr("Show in folder"); onTriggered: Qt.openUrlExternally(page.library.folderUrl(page.menuGame.path)) }
    }
}
