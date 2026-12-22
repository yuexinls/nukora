// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// Credits: the artwork Nukora uses (with the attribution its licence asks for)
// and the software it is built on. Links open in the browser.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import NukoraStyle

Dialog {
    id: dialog

    title: qsTr("Credits")
    modal: true

    component Entry: Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        textFormat: Text.StyledText
        color: Theme.textSecondary
        lineHeight: 1.15
        onLinkActivated: (link) => Qt.openUrlExternally(link)
        HoverHandler { cursorShape: parent.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor }
    }

    contentItem: Flickable {
        implicitHeight: lines.implicitHeight
        contentHeight: lines.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        ColumnLayout {
        id: lines
        width: parent.width - 12
        spacing: 10
        Heading { text: "Nukora " + Qt.application.version; font.pixelSize: Theme.title }
        Label { text: qsTr("Artwork"); font.weight: Font.DemiBold; }
        Entry {
            objectName: "controllerCredit"
            text: "NES controller: <i>Nes controller.svg</i> by "
                  + "<a href=\"https://commons.wikimedia.org/w/index.php?title=User:Fant0men&action=edit&redlink=1\">Fant0men</a>, via "
                  + "<a href=\"https://commons.wikimedia.org/wiki/File:Nes_controller.svg\">Wikimedia Commons</a>, licensed "
                  + "<a href=\"https://creativecommons.org/licenses/by-sa/3.0/\">CC BY-SA 3.0</a>. "
                  + "Logo removed; the changed drawing is under the same licence."
        }
        Entry {
            objectName: "snesControllerCredit"
            text: "SNES controller: <i>SNES controller.svg</i> by Open Clip Art Library user DhulKarnain, "
                  + "uploaded to <a href=\"https://commons.wikimedia.org/wiki/File:SNES_controller.svg\">Wikimedia Commons</a> by "
                  + "<a href=\"https://commons.wikimedia.org/wiki/User:Drilnoth\">Drilnoth</a>, "
                  + "<a href=\"https://creativecommons.org/publicdomain/zero/1.0/\">CC0 1.0</a>."
        }
        Entry {
            objectName: "gameBoyCredit"
            text: "Game Boy: <i>Gameboy.svg</i> by Open Clip Art Library user vorre, uploaded to "
                  + "<a href=\"https://commons.wikimedia.org/wiki/File:Gameboy.svg\">Wikimedia Commons</a> by "
                  + "<a href=\"https://commons.wikimedia.org/wiki/User:Mizunoryu\">Mizunoryu</a>, "
                  + "<a href=\"https://creativecommons.org/publicdomain/zero/1.0/\">CC0 1.0</a>. Wordmark removed."
        }
        Entry {
            objectName: "gamepadCredit"
            text: "Xbox and PlayStation gamepads: <a href=\"https://opengameart.org/content/8th-gen-console-vector-gamepad-collection\">8th Gen Console Vector Gamepad Collection</a> "
                  + "by TheHoodieGuy02, via OpenGameArt, <a href=\"https://creativecommons.org/publicdomain/zero/1.0/\">CC0 1.0</a>. We changed the colors a little bit."
        }
        Entry {
            objectName: "consoleCredit"
            text: "Console photos: <a href=\"https://commons.wikimedia.org/wiki/User:Evan-Amos\">Evan-Amos</a>, via Wikimedia Commons, "
                  + "public domain. Nintendo's logos removed."
        }
        Entry {
            objectName: "iconCredit"
            text: "Icons: <a href=\"https://lucide.dev/\">Lucide</a> (ISC licence)"
        }
        Entry {
            objectName: "fontCredit"
            text: "Fonts: <a href=\"https://github.com/rsms/inter\">Inter</a> by The Inter Project Authors and "
                  + "<a href=\"https://github.com/googlefonts/manrope\">Manrope</a> by The Manrope Project Authors "
                  + "(<a href=\"https://openfontlicense.org/\">SIL Open Font License 1.1</a>)"
        }
        Label { text: qsTr("Built with"); font.weight: Font.DemiBold; Layout.topMargin: 6 }
        Entry { text: "<a href=\"https://www.qt.io/\">Qt 6</a> (LGPL v3)" }
        Entry { text: "<a href=\"https://www.libsdl.org/\">SDL 2</a> (zlib licence): sound and gamepads" }
        Entry { text: "<a href=\"https://github.com/RetroAchievements/rcheevos\">rcheevos</a> by RetroAchievements (MIT): achievements" }
        Label { text: qsTr("Services"); font.weight: Font.DemiBold; Layout.topMargin: 6 }
        Entry {
            text: "Game names and box art from <a href=\"https://www.libretro.com/\">libretro</a>'s "
                  + "<a href=\"https://github.com/libretro/libretro-database\">game database</a> and "
                  + "<a href=\"https://github.com/libretro-thumbnails/libretro-thumbnails\">thumbnails</a>"
        }
        Entry { text: "Achievements by <a href=\"https://retroachievements.org/\">RetroAchievements</a>" }
        Entry {
            Layout.topMargin: 6
            text: "Nukora is licensed under the <a href=\"https://mozilla.org/MPL/2.0/\">Mozilla Public License 2.0</a>."
        }
    }
    }
}
