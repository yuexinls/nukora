// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// The running game's RetroAchievements: badge, title, description, points,
// unlocked or not (unlocked first). Softcore only (see Achievements).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Nukora
import NukoraStyle

Dialog {
    id: dialog

    required property Achievements achievements
    property Library library: null
    property Backend backend: null
    // A game of the library ("" = the running game). Not running: its list as last seen.
    property string hash: ""
    property string gameTitle: ""
    property var items: []
    readonly property bool live: hash === "" || (backend !== null && hash === backend.gameHash && achievements.gameActive)
    readonly property bool signedOut: live && !achievements.loggedIn
    readonly property bool noGame: live && !signedOut && backend !== null && !backend.hasGame
    signal signInRequested()
    readonly property int unlockedCount: items.filter(a => a.unlocked).length

    function reload() {
        if (!live) { items = library ? library.storedAchievements(hash) : []; return }
        const list = achievements.achievementList()  // badges: the saved files when there are
        if (library) for (const a of list) a.badge = library.localBadge(a.badge)
        items = list
    }

    title: gameTitle !== "" ? qsTr("Achievements · %1").arg(gameTitle) : qsTr("Achievements")
    modal: true
    onAboutToShow: reload()
    onClosed: { hash = ""; gameTitle = "" }
    Connections {
        target: dialog.achievements
        function onProgressChanged() { if (dialog.visible) dialog.reload() }
    }

    contentItem: ColumnLayout {
        spacing: Theme.spaceM
        // Nothing to list, and why.
        Item {
            objectName: "achievementsEmpty"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: dialog.noGame || dialog.signedOut
            Column {
                anchors.centerIn: parent
                width: Math.min(parent.width, 380)
                spacing: Theme.spaceM
                Icon { anchors.horizontalCenter: parent.horizontalCenter; icon: "trophy"; size: 40; color: Theme.brand }
                Heading {
                    objectName: "achievementsHint"
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    font.pixelSize: Theme.title
                    text: dialog.signedOut ? qsTr("Sign in to earn achievements!") : qsTr("Start a game to see your achievements!")
                }
                Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    color: Theme.textSecondary
                    text: dialog.signedOut ? qsTr("Nukora uses RetroAchievements. An account is free.")
                                           : qsTr("The games you have played also show theirs on their page in the library.")
                }
                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: dialog.signedOut
                    focus: visible
                    highlighted: true
                    text: qsTr("Sign in")
                    onClicked: { dialog.close(); dialog.signInRequested() }
                }
            }
        }
        Label {
            visible: list.visible
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.textSecondary
            text: !dialog.live ? qsTr("%1 of %2 unlocked").arg(dialog.unlockedCount).arg(dialog.items.length)
                  : dialog.achievements.gameStatus !== "" ? dialog.achievements.gameStatus
                  : qsTr("%1 of %2 unlocked").arg(dialog.achievements.unlockedCount).arg(dialog.achievements.totalCount)
        }
        ListView {
            id: list
            visible: !dialog.noGame && !dialog.signedOut
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: 380
            clip: true
            spacing: 4
            model: dialog.items
            focus: true
            activeFocusOnTab: true
            keyNavigationEnabled: true
            highlightMoveDuration: Theme.fast
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                id: entry
                required property var modelData
                width: ListView.view.width
                height: line.implicitHeight + 20
                radius: Theme.radiusButton
                color: Theme.background
                border.width: ListView.isCurrentItem && list.activeFocus ? 2 : 0
                border.color: Theme.brandHighlight
                RowLayout {
                    id: line
                    anchors.fill: parent
                    anchors.margins: 10
                    anchors.rightMargin: Theme.spaceL
                    spacing: Theme.spaceM
                    Image {
                        Layout.preferredWidth: 48
                        Layout.preferredHeight: 48
                        source: entry.modelData.badge
                        sourceSize.width: 96
                        asynchronous: true
                        fillMode: Image.PreserveAspectFit
                        opacity: entry.modelData.unlocked ? 1 : 0.4
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3
                        Label { Layout.fillWidth: true; text: entry.modelData.title; font.weight: Font.DemiBold; elide: Text.ElideRight; color: entry.modelData.unlocked ? Theme.text : Theme.textSecondary }
                        Label { Layout.fillWidth: true; text: entry.modelData.description; wrapMode: Text.WordWrap; font.pixelSize: Theme.small; color: Theme.textSecondary }
                        Label { visible: entry.modelData.progress !== ""; text: entry.modelData.progress; font.pixelSize: Theme.caption; color: Theme.textSecondary }
                        Label { visible: entry.modelData.disabled === true; text: qsTr("Cannot unlock in Nukora yet (unsupported)"); color: Theme.danger; font.pixelSize: Theme.caption }
                    }
                    Icon { visible: entry.modelData.unlocked; icon: "check"; color: Theme.brandHighlight }
                    Label { text: qsTr("%1 pts").arg(entry.modelData.points); font.pixelSize: Theme.small; color: Theme.textSecondary }
                }
            }
        }
    }
}
