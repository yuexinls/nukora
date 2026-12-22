// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// Every screenshot, newest first, any console. Click one to see it large.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Nukora
import NukoraStyle

FocusScope {
    id: page

    required property ScreenshotModel shots
    signal screenshotRequested(var shot)
    function focusPage() { grid.forceActiveFocus() }
    function step(by) {}
    function start() {}

    onVisibleChanged: if (visible) shots.refresh()
    Component.onCompleted: shots.refresh()

    RowLayout {
        id: head
        x: Theme.spaceXl
        y: Theme.spaceXl
        width: parent.width - 2 * Theme.spaceXl
        Heading { Layout.fillWidth: true; text: qsTr("Screenshots"); font.pixelSize: 24 }
        Label {
            visible: page.shots.count > 0
            text: page.shots.count === 1 ? qsTr("1 picture") : qsTr("%1 pictures").arg(page.shots.count)
            color: Theme.textSecondary
            font.pixelSize: Theme.small
        }
    }
    GridView {
        id: grid
        objectName: "screenshotGrid"
        function show() { if (currentItem) page.screenshotRequested(currentItem.shot) }
        anchors.fill: parent
        anchors.topMargin: head.y + head.height + Theme.spaceM
        anchors.leftMargin: Theme.spaceXl - 6
        anchors.rightMargin: Theme.spaceXl - 6
        clip: true
        focus: true
        activeFocusOnTab: true
        keyNavigationEnabled: true
        highlightMoveDuration: 0
        boundsBehavior: Flickable.StopAtBounds
        model: page.shots
        cellWidth: Math.floor(width / Math.max(1, Math.floor(width / 230)))
        cellHeight: Math.round((cellWidth - 28) * 240 / 256) + 76
        ScrollBar.vertical: ScrollBar {}
        Keys.onReturnPressed: show()
        Keys.onEnterPressed: show()
        delegate: Item {
            id: tile
            required property int index
            required property string url
            required property string path
            required property string title
            required property string system
            required property string timeText
            readonly property bool selected: GridView.isCurrentItem
            readonly property var shot: ({ url: url, path: path, title: title, timeText: timeText })
            width: grid.cellWidth
            height: grid.cellHeight
            Rectangle {
                anchors.fill: parent
                anchors.margins: 6
                radius: Theme.radiusCard
                color: over.hovered ? Theme.elevated : Theme.surface
                Behavior on color { ColorAnimation { duration: Theme.fast } }
                border.width: tile.selected && grid.activeFocus ? 2 : 1
                border.color: tile.selected && grid.activeFocus ? Theme.brandHighlight : Theme.borderSubtle
                Image {
                    anchors.fill: parent
                    anchors.margins: 8
                    anchors.bottomMargin: 54
                    source: tile.url
                    sourceSize.width: 320
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                }
                Column {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: 10
                    spacing: 2
                    Label { width: parent.width; text: tile.title; elide: Text.ElideRight; font.weight: Font.DemiBold; font.pixelSize: Theme.small }
                    Label {
                        width: parent.width
                        text: (tile.system !== "" ? tile.system + "  ·  " : "") + tile.timeText
                        color: Theme.textSecondary
                        font.pixelSize: Theme.caption
                        elide: Text.ElideRight
                    }
                }
                HoverHandler { id: over; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: { grid.currentIndex = tile.index; grid.forceActiveFocus(); grid.show() } }
            }
        }
    }
    Column {
        anchors.centerIn: parent
        visible: page.shots.count === 0
        spacing: Theme.spaceM
        Icon { anchors.horizontalCenter: parent.horizontalCenter; icon: "image"; size: 36; color: Theme.textDisabled }
        Heading { text: qsTr("No screenshots yet"); font.pixelSize: Theme.title; anchors.horizontalCenter: parent.horizontalCenter }
        Label { text: qsTr("Press F12 in a game to take one"); color: Theme.textSecondary; anchors.horizontalCenter: parent.horizontalCenter }
    }
}
