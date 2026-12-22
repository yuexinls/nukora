// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// One game's page: its cover, what is known about it, the play button, then
// its achievements, screenshots and file.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Nukora
import NukoraStyle

FocusScope {
    id: page

    required property GameListModel games
    required property Library library
    property ScreenshotModel shots: null
    property string hash: ""
    property string backText
    property var game: ({})
    property var achievements: []
    property var pictures: []
    signal backRequested()
    signal play(string path)
    signal optionsRequested(Item button)
    signal modsRequested()
    signal raceRequested()
    signal achievementsRequested()
    signal screenshotRequested(var shot)

    function focusPlay() { playButton.forceActiveFocus(Qt.TabFocusReason) }
    function reload() {
        if (hash === "") { game = {}; achievements = []; pictures = []; return }
        game = games.game(hash)
        achievements = (game.achTotal || 0) > 0 ? library.storedAchievements(hash) : []
        pictures = shots && game.path ? shots.ofGame(game.path, 12) : []
    }
    onHashChanged: { scroll.contentY = 0; if (hash !== "" && shots) shots.refresh(); reload() }
    Connections { target: page.games; function onCountChanged() { if (page.visible) page.reload() } }
    Connections { target: page.shots; ignoreUnknownSignals: true; function onCountChanged() { if (page.visible) page.reload() } }
    onVisibleChanged: if (visible) { if (shots) shots.refresh(); reload() }

    readonly property bool wide: width > 860
    readonly property string fileName: (game.path || "").split(/[\\/]/).pop()

    component Fact: Column {
        property string label
        property string value
        spacing: 3
        Label { text: parent.label; font.pixelSize: Theme.caption; color: Theme.textSecondary }
        Label { text: parent.value; font.weight: Font.DemiBold; font.pixelSize: 15 }
    }
    component Section: Rectangle {
        default property alias content: inside.data
        property string title
        property alias action: actionButton
        Layout.fillWidth: true
        implicitHeight: inside.implicitHeight + sectionHead.height + 3 * Theme.spaceL
        radius: Theme.radiusCard
        color: Theme.surface
        border.color: Theme.borderSubtle
        Heading {
            id: sectionHead
            x: Theme.spaceXl - 4
            y: Theme.spaceL
            text: parent.title
            font.pixelSize: Theme.title
        }
        ToolButton {
            id: actionButton
            anchors.right: parent.right
            anchors.rightMargin: Theme.spaceM
            anchors.verticalCenter: sectionHead.verticalCenter
            visible: text !== ""
        }
        ColumnLayout {
            id: inside
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: sectionHead.bottom
            anchors.leftMargin: Theme.spaceXl - 4
            anchors.rightMargin: Theme.spaceXl - 4
            anchors.topMargin: Theme.spaceL
            spacing: Theme.spaceM
        }
    }

    Flickable {
        id: scroll
        anchors.fill: parent
        contentWidth: width
        contentHeight: body.implicitHeight + 2 * Theme.spaceXl
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: body
            x: Theme.spaceXl
            y: Theme.spaceL
            width: Math.min(parent.width - 2 * Theme.spaceXl, 1120)
            spacing: Theme.spaceL

            Button {
                flat: true
                icon.name: "arrow-left"
                text: page.backText
                Layout.leftMargin: -12
                onClicked: page.backRequested()
            }

            // ---- the game ----
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: Math.max(hero.implicitHeight, 236) + 2 * Theme.spaceXl
                radius: Theme.radiusCard
                color: Theme.surface
                border.color: Theme.borderSubtle
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: Theme.spaceXl
                    spacing: Theme.spaceXl
                    GameCover {
                        readonly property var its: Consoles.find(page.game.system)
                        Layout.preferredHeight: 236
                        Layout.preferredWidth: Math.round(Math.min(page.wide ? 300 : 200, 236 * (its ? its.cover : 1)))
                        boxart: page.game.boxart || ""
                        snapshot: page.game.snapshot || ""
                        title: page.game.title || ""
                    }
                    ColumnLayout {
                        id: hero
                        Layout.fillWidth: true
                        spacing: Theme.spaceM
                        Label { text: page.game.systemName || ""; color: Theme.brandHighlight; font.weight: Font.Medium; font.pixelSize: Theme.small }
                        Heading {
                            objectName: "detailsTitle"
                            Layout.fillWidth: true
                            text: page.game.title || ""
                            font.pixelSize: page.width > 620 ? Theme.display : 22
                            wrapMode: Text.WordWrap
                            maximumLineCount: 3
                            elide: Text.ElideRight
                        }
                        Flow {
                            Layout.fillWidth: true
                            visible: (page.game.tags || []).length > 0
                            spacing: 6
                            Repeater { model: page.game.tags || []; delegate: Chip { required property string modelData; text: modelData } }
                        }
                        Flow {
                            Layout.fillWidth: true
                            Layout.topMargin: 4
                            spacing: 32
                            Fact { label: qsTr("Time played"); value: page.game.playedText || "" }
                            Fact { label: qsTr("Last played"); value: page.game.lastPlayedText || "" }
                            Fact {
                                visible: (page.game.achTotal || 0) > 0
                                label: qsTr("Achievements")
                                value: qsTr("%1 of %2").arg(page.game.achUnlocked || 0).arg(page.game.achTotal || 0)
                            }
                        }
                        RowLayout {
                            Layout.topMargin: Theme.spaceS
                            spacing: Theme.spaceS
                            Button {
                                id: playButton
                                objectName: "playButton"
                                implicitHeight: 46
                                leftPadding: 28
                                rightPadding: 32
                                highlighted: true
                                focus: true
                                icon.name: "play-filled"
                                text: qsTr("Play")
                                font.pixelSize: 16
                                font.weight: Font.DemiBold
                                onClicked: page.play(page.game.path)
                            }
                            Button {
                                objectName: "raceButton"
                                implicitHeight: 46
                                icon.name: "flag"
                                text: qsTr("Race")
                                onClicked: page.raceRequested()
                            }
                            Button {
                                objectName: "favoriteButton"
                                implicitHeight: 46
                                implicitWidth: 46
                                icon.name: page.game.favorite ? "heart-filled" : "heart"
                                checked: !!page.game.favorite
                                onClicked: page.library.setFavorite(page.hash, !page.game.favorite)
                                ToolTip.visible: hovered
                                ToolTip.delay: 600
                                ToolTip.text: page.game.favorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
                            }
                            Button {
                                id: more
                                implicitHeight: 46
                                implicitWidth: 46
                                icon.name: "ellipsis"
                                onClicked: page.optionsRequested(more)
                            }
                        }
                    }
                    Column {  // where it was left
                        Layout.alignment: Qt.AlignTop
                        visible: page.wide && !!page.game.snapshot && !!page.game.boxart
                        spacing: Theme.spaceS
                        Image {
                            width: 250
                            height: 236 - Theme.spaceXl
                            source: page.visible ? page.game.snapshot || "" : ""
                            sourceSize.width: 512
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                        }
                        Label { width: 250; horizontalAlignment: Text.AlignHCenter; text: qsTr("Where you left off"); font.pixelSize: Theme.caption; color: Theme.textSecondary }
                    }
                }
            }

            // ---- achievements ----
            Section {
                visible: page.achievements.length > 0
                title: qsTr("Achievements")
                action.text: qsTr("See all")
                action.onClicked: page.achievementsRequested()
                Rectangle {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 420
                    implicitHeight: 6
                    radius: 3
                    color: Theme.elevatedHover
                    Rectangle {
                        width: parent.width * (page.game.achTotal ? page.game.achUnlocked / page.game.achTotal : 0)
                        height: parent.height
                        radius: 3
                        color: Theme.brand
                    }
                }
                Flow {
                    objectName: "achievementBadges"
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: page.achievements.slice(0, 24)
                        delegate: Image {
                            required property var modelData
                            width: 44
                            height: 44
                            source: modelData.badge
                            sourceSize.width: 88
                            asynchronous: true
                            fillMode: Image.PreserveAspectFit
                            opacity: modelData.unlocked ? 1 : 0.35
                            HoverHandler { id: over }
                            ToolTip.visible: over.hovered
                            ToolTip.delay: 300
                            ToolTip.text: modelData.title + "\n" + modelData.description
                        }
                    }
                }
            }

            // ---- screenshots ----
            Section {
                visible: page.pictures.length > 0
                title: qsTr("Screenshots")
                ListView {
                    id: strip
                    objectName: "gameShots"
                    Layout.fillWidth: true
                    implicitHeight: 132
                    orientation: ListView.Horizontal
                    activeFocusOnTab: true
                    keyNavigationEnabled: true
                    clip: true
                    spacing: 10
                    model: page.pictures
                    boundsBehavior: Flickable.StopAtBounds
                    Keys.onReturnPressed: if (currentIndex >= 0) page.screenshotRequested(page.pictures[currentIndex])
                    delegate: Rectangle {
                        id: shot
                        required property var modelData
                        required property int index
                        width: 148
                        height: 132
                        radius: Theme.radiusInput
                        color: Theme.background
                        border.width: ListView.isCurrentItem && strip.activeFocus ? 2 : 1
                        border.color: ListView.isCurrentItem && strip.activeFocus ? Theme.brandHighlight : Theme.borderSubtle
                        Image {
                            anchors.fill: parent
                            anchors.margins: 5
                            source: shot.modelData.url
                            sourceSize.width: 320
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                        }
                        TapHandler { onTapped: { strip.currentIndex = shot.index; page.screenshotRequested(shot.modelData) } }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                    }
                }
            }

            // ---- the file ----
            Section {
                title: qsTr("Game file")
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: Theme.spaceXl
                    rowSpacing: Theme.spaceS
                    Label { text: qsTr("File"); color: Theme.textSecondary; font.pixelSize: Theme.small }
                    Label { Layout.fillWidth: true; text: page.fileName; elide: Text.ElideMiddle; font.pixelSize: Theme.small }
                    Label { visible: dbName.visible; text: qsTr("Known as"); color: Theme.textSecondary; font.pixelSize: Theme.small }
                    Label { id: dbName; visible: text !== ""; Layout.fillWidth: true; text: page.game.dbName || ""; elide: Text.ElideRight; font.pixelSize: Theme.small }
                }
                RowLayout {
                    spacing: Theme.spaceS
                    Button { icon.name: "folder-open"; text: qsTr("Show in folder"); onClicked: Qt.openUrlExternally(page.library.folderUrl(page.game.path)) }
                    Button { icon.name: "puzzle"; text: qsTr("Mods"); onClicked: page.modsRequested() }
                }
            }
        }
    }
}
