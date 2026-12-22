// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// The first screen: the consoles side by side, one selected. Left and Right
// (keys, D-pad, wheel, the arrows, a click, a drag) choose; Enter, a click on
// the selected one or the button opens its games. Below: the last game played.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Nukora
import NukoraStyle

FocusScope {
    id: page

    required property GameListModel games
    property alias currentIndex: carousel.currentIndex
    readonly property var current: Consoles.list[Math.max(0, carousel.currentIndex)]
    signal opened(string id)
    signal play(string path)
    signal addFolderRequested()

    function focusPage() { carousel.forceActiveFocus() }
    function step(by) {
        carousel.currentIndex = Math.max(0, Math.min(carousel.count - 1, carousel.currentIndex + by))
        carousel.forceActiveFocus()
    }
    function open() { if (current.ready) opened(current.id) }
    function start() { if (last.hash) play(last.path) }
    function countText(id) {
        const n = games.counts[id] || 0
        return n === 0 ? qsTr("No games yet") : n === 1 ? qsTr("1 game") : qsTr("%1 games").arg(n)
    }
    readonly property var last: games.lastGame

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: Theme.spaceXl
        anchors.bottomMargin: Theme.spaceXl
        spacing: 0

        Item { Layout.fillHeight: true; Layout.preferredHeight: 1 }

        Item {
            id: stage
            Layout.fillWidth: true
            Layout.preferredHeight: carousel.cardHeight + 16

            ListView {
                id: carousel
                objectName: "consoleCarousel"
                // The selected card is large; its neighbours stay readable.
                readonly property real cardHeight: Math.max(210, Math.min(440, page.height - 300))
                readonly property real cardWidth: cardHeight * 0.96
                anchors.fill: parent
                focus: true
                activeFocusOnTab: true
                orientation: ListView.Horizontal
                model: Consoles.list
                spacing: Theme.spaceL
                clip: false
                cacheBuffer: 2000  // (six cards: keep them all)
                snapMode: ListView.NoSnap
                // (Not StrictlyEnforceRange: it changes the selection when the window is resized.)
                highlightRangeMode: ListView.ApplyRange
                leftMargin: preferredHighlightBegin
                rightMargin: preferredHighlightBegin
                function center() { positionViewAtIndex(currentIndex, ListView.Center) }
                onWidthChanged: Qt.callLater(center)
                onCardWidthChanged: Qt.callLater(center)
                // After a drag, the card nearest to the middle is the selected one.
                onMovementEnded: { const i = indexAt(contentX + width / 2, height / 2); if (i >= 0) currentIndex = i }
                preferredHighlightBegin: (width - cardWidth) / 2
                preferredHighlightEnd: preferredHighlightBegin + cardWidth
                highlightMoveDuration: Theme.slow
                boundsBehavior: Flickable.StopAtBounds
                Keys.onLeftPressed: page.step(-1)   // (at an end too: nothing beside the consoles to go to)
                Keys.onRightPressed: page.step(1)
                Keys.onReturnPressed: page.open()
                Keys.onEnterPressed: page.open()
                Keys.onSpacePressed: page.open()

                delegate: Item {
                    id: slot
                    required property var modelData
                    required property int index
                    readonly property bool selected: ListView.isCurrentItem
                    width: carousel.cardWidth
                    height: carousel.height

                    Rectangle {
                        id: card
                        anchors.centerIn: parent
                        width: carousel.cardWidth
                        height: carousel.cardHeight
                        scale: slot.selected ? 1 : 0.88
                        Behavior on scale { NumberAnimation { duration: Theme.slow; easing.type: Theme.easing } }
                        radius: Theme.radiusCard
                        color: slot.selected ? Theme.elevated : pointer.hovered ? Theme.surfaceHover : Theme.surface
                        Behavior on color { ColorAnimation { duration: Theme.fast } }
                        border.width: slot.selected ? 2 : 1
                        border.color: !slot.selected ? Theme.borderSubtle
                                      : !slot.modelData.ready ? Theme.border
                                      : carousel.activeFocus ? Theme.brandHighlight : Theme.brand

                        ConsoleArt {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.bottom: caption.top
                            anchors.margins: Theme.spaceL + 4
                            anchors.bottomMargin: Theme.spaceM
                            console_: slot.modelData
                            opacity: slot.modelData.ready ? 1 : 0.35
                        }
                        Column {
                            id: caption
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            anchors.margins: Theme.spaceL
                            spacing: 6
                            Heading {
                                width: parent.width
                                horizontalAlignment: Text.AlignHCenter
                                text: slot.modelData.id === "nes" ? slot.modelData.label : slot.modelData.name
                                font.pixelSize: carousel.cardWidth < 230 ? Theme.title : Theme.heading
                                elide: Text.ElideRight
                                color: slot.modelData.ready ? Theme.text : Theme.textDisabled
                            }
                            Label {
                                width: parent.width
                                horizontalAlignment: Text.AlignHCenter
                                text: slot.modelData.ready ? page.countText(slot.modelData.id) : qsTr("In development")
                                font.pixelSize: Theme.small
                                color: slot.modelData.ready ? Theme.textSecondary : Theme.textDisabled
                            }
                        }
                        HoverHandler {
                            id: pointer
                            cursorShape: slot.modelData.ready || !slot.selected ? Qt.PointingHandCursor : Qt.ArrowCursor
                        }
                        TapHandler {
                            onTapped: {
                                carousel.forceActiveFocus()
                                if (slot.selected) page.open()
                                else carousel.currentIndex = slot.index
                            }
                        }
                    }
                }

                WheelHandler {  // one console per notch (or per swipe on a touchpad)
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                    property real turned: 0
                    onWheel: (event) => {
                        turned += event.angleDelta.y !== 0 ? event.angleDelta.y : event.angleDelta.x
                        if (Math.abs(turned) < 120) return
                        page.step(turned > 0 ? -1 : 1)
                        turned = 0
                    }
                }
            }

            Button {
                anchors.left: parent.left
                anchors.leftMargin: Theme.spaceL
                anchors.verticalCenter: parent.verticalCenter
                icon.name: "chevron-left"
                iconSize: 22
                focusPolicy: Qt.NoFocus
                visible: carousel.currentIndex > 0
                onClicked: page.step(-1)
            }
            Button {
                anchors.right: parent.right
                anchors.rightMargin: Theme.spaceL
                anchors.verticalCenter: parent.verticalCenter
                icon.name: "chevron-right"
                iconSize: 22
                focusPolicy: Qt.NoFocus
                visible: carousel.currentIndex < carousel.count - 1
                onClicked: page.step(1)
            }
        }

        Row {  // where you are
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: Theme.spaceL
            spacing: 6
            Repeater {
                model: Consoles.list.length
                delegate: Rectangle {
                    required property int index
                    width: index === carousel.currentIndex ? 20 : 6
                    height: 6
                    radius: 3
                    color: index === carousel.currentIndex ? Theme.brand : Theme.border
                    Behavior on width { NumberAnimation { duration: Theme.normal; easing.type: Theme.easing } }
                }
            }
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: Theme.spaceL
            text: page.current.about
            color: Theme.textSecondary
        }
        Button {
            objectName: "openConsole"
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: Theme.spaceM
            Layout.minimumWidth: 180
            implicitHeight: 42
            highlighted: page.current.ready
            enabled: page.current.ready
            text: page.current.ready ? qsTr("Open library") : qsTr("Not available yet")
            onClicked: page.open()
        }

        Item { Layout.fillHeight: true; Layout.preferredHeight: 1 }

        // The last game played, or the first thing to do.
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Math.min(page.width - 2 * Theme.spaceXl, 520)
            Layout.preferredHeight: 68
            visible: !!page.last.hash || page.games.total === 0
            radius: Theme.radiusCard
            color: Theme.surface
            border.color: Theme.borderSubtle
            border.width: 2
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: Theme.spaceM
                spacing: Theme.spaceM
                Image {
                    Layout.preferredWidth: 48
                    Layout.preferredHeight: 48
                    visible: status === Image.Ready
                    source: page.last.boxart || page.last.snapshot || ""
                    sourceSize.width: 96
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                }
                Column {
                    Layout.fillWidth: true
                    Layout.leftMargin: page.last.hash ? 0 : 6
                    spacing: 3
                    Label {
                        width: parent.width
                        text: page.last.hash ? page.last.title : qsTr("Add a folder with your games")
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    Label {
                        width: parent.width
                        text: page.last.hash ? page.last.systemName + "  ·  Played " + page.last.lastPlayedText : qsTr("Or drop a game on this window")
                        font.pixelSize: Theme.caption
                        color: Theme.textSecondary
                        elide: Text.ElideRight
                    }
                }
                Button {
                    objectName: "continueButton"
                    text: page.last.hash ? qsTr("Continue") : qsTr("Add a folder")
                    icon.name: page.last.hash ? "play-filled" : "plus"
                    iconSize: 14
                    onClicked: page.last.hash ? page.play(page.last.path) : page.addFolderRequested()
                }
            }
        }
    }
}
