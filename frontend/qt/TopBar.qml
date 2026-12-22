// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// The bar across the top: Nukora's menu, the pages, and in a game its name
// and what is needed at hand. Hidden in a game in fullscreen.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Nukora
import NukoraStyle

Rectangle {
    id: bar

    required property Backend backend
    required property string page       // "home", "library", "screenshots"
    property bool hasLibrary: false
    property bool hasScreenshots: false
    property bool fullscreen: false
    signal menuRequested()
    signal pageRequested(string page)
    signal gameMenuRequested()
    signal leaveRequested()
    signal settingsRequested()
    signal fullscreenRequested()
    readonly property Item menuButton: logo
    readonly property bool roomy: width > 700

    implicitHeight: 52
    color: Theme.elevated

    // (None of these takes the focus from the game.)
    component BarButton: ToolButton {
        property string hint
        focusPolicy: bar.backend.hasGame ? Qt.NoFocus : Qt.StrongFocus
        ToolTip.visible: hovered && hint !== ""
        ToolTip.delay: 600
        ToolTip.text: hint
    }
    component Tab: ItemDelegate {
        id: tab
        property string target
        implicitHeight: bar.implicitHeight - 1
        leftPadding: 14
        rightPadding: 14
        highlighted: bar.page === target
        onClicked: bar.pageRequested(target)
        contentItem: Label {
            text: tab.text
            font: tab.font
            color: tab.ink
            verticalAlignment: Text.AlignVCenter
        }
        background: Item {
            Rectangle {
                anchors.bottom: parent.bottom
                x: 10
                width: parent.width - 20
                height: 2
                radius: 1
                color: Theme.brand
                visible: tab.highlighted
            }
            Rectangle {
                anchors.fill: parent
                anchors.margins: 6
                radius: Theme.radiusInput
                color: "transparent"
                border.width: 2
                border.color: Theme.brandHighlight
                visible: tab.visualFocus
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.spaceS
        anchors.rightMargin: Theme.spaceS
        spacing: Theme.spaceXs

        ToolButton {
            id: logo
            objectName: "menuButton"
            implicitHeight: 36
            contentItem: Row {
                spacing: 8
                Image {
                    anchors.verticalCenter: parent.verticalCenter
                    source: "icons/nukora.png"
                    sourceSize: Qt.size(48, 48)
                    width: 24
                    height: 24
                    smooth: true
                }
                Heading {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: bar.roomy
                    text: "Nukora"
                    font.pixelSize: Theme.title
                }
                Icon { anchors.verticalCenter: parent.verticalCenter; icon: "chevron-down"; size: 14 }
            }
            onClicked: bar.menuRequested()
        }
        Item { Layout.preferredWidth: Theme.spaceS }

        // Without a game: the pages.
        RowLayout {
            visible: !bar.backend.hasGame && bar.hasLibrary
            spacing: 0
            Tab { objectName: "homeTab"; text: qsTr("Consoles"); target: "home" }
            Tab { objectName: "libraryTab"; text: qsTr("Library"); target: "library" }
            Tab { objectName: "screenshotsTab"; text: qsTr("Screenshots"); target: "screenshots"; visible: bar.hasScreenshots }
        }

        // In a game: back, its name, its state.
        Button {
            visible: bar.backend.hasGame && bar.hasLibrary
            flat: true
            icon.name: "arrow-left"
            text: bar.roomy ? qsTr("Library") : ""
            focusPolicy: Qt.NoFocus
            onClicked: bar.leaveRequested()
        }
        Column {
            visible: bar.backend.hasGame
            Layout.fillWidth: true
            Layout.leftMargin: Theme.spaceS
            spacing: 1
            Label {
                width: parent.width
                text: bar.backend.gameName
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            Label {
                width: parent.width
                visible: bar.roomy
                font.pixelSize: Theme.caption
                color: bar.backend.paused || bar.backend.fastForward ? Theme.brandHighlight : Theme.textSecondary
                text: bar.backend.paused ? qsTr("Paused") : bar.backend.fastForward ? qsTr("Fast-forward") : bar.backend.systemName
                elide: Text.ElideRight
            }
        }
        Item { visible: !bar.backend.hasGame; Layout.fillWidth: true }

        BarButton {
            visible: bar.backend.hasGame
            icon.name: bar.backend.paused ? "play" : "pause"
            hint: bar.backend.paused ? qsTr("Resume (P)") : qsTr("Pause (P)")
            onClicked: bar.backend.paused = !bar.backend.paused
        }
        BarButton {
            visible: bar.backend.hasGame && bar.roomy && bar.backend.race.state === Race.Idle
            icon.name: "save"
            hint: qsTr("Save state in slot %1 (F5)").arg(bar.backend.slot)
            onClicked: bar.backend.saveState()
        }
        BarButton {
            visible: bar.backend.hasGame && bar.roomy
            objectName: "screenshotButton"
            icon.name: "camera"
            hint: qsTr("Screenshot (F12)")
            onClicked: bar.backend.screenshot()
        }
        BarButton {
            icon.name: bar.backend.muted ? "volume-x" : "volume-2"
            visible: bar.backend.hasGame
            hint: bar.backend.muted ? qsTr("Sound on (M)") : qsTr("Mute (M)")
            onClicked: bar.backend.muted = !bar.backend.muted
        }
        BarButton {
            icon.name: bar.fullscreen ? "minimize" : "maximize"
            hint: qsTr("Fullscreen (F11)")
            onClicked: bar.fullscreenRequested()
        }
        BarButton {
            visible: !bar.backend.hasGame
            icon.name: "settings"
            hint: qsTr("Settings (Ctrl+,)")
            onClicked: bar.settingsRequested()
        }
        BarButton {
            visible: bar.backend.hasGame
            icon.name: "menu"
            hint: qsTr("Game menu (Esc)")
            onClicked: bar.gameMenuRequested()
        }
    }
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
}
