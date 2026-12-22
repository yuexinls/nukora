// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// The consoles the interface shows, in this order: those Nukora plays, then
// those in development. `cover` is the usual shape of the console's box art
// (width / height).
pragma Singleton
import QtQuick

QtObject {
    readonly property var list: [
        { id: "nes", name: "Nintendo Entertainment System", label: "NES", about: qsTr("Home console, 1983"), art: "art/consoles/nes.png", small: "art/consoles/nes-small.png", cover: 0.72, ready: true },
        { id: "snes", name: "Super Nintendo", label: "SNES", about: qsTr("Home console, 1990"), art: "art/consoles/snes.png", small: "art/consoles/snes-small.png", cover: 1.37, ready: true },
        { id: "gb", name: "Game Boy", label: "GB", about: qsTr("Handheld, 1989"), art: "art/consoles/gb.png", small: "art/consoles/gb-small.png", cover: 1.0, ready: true },
        { id: "gbc", name: "Game Boy Color", label: "GBC", about: qsTr("Handheld, 1998"), art: "art/consoles/gbc.png", small: "art/consoles/gbc-small.png", cover: 1.0, ready: true },
        { id: "gba", name: "Game Boy Advance", label: "GBA", about: qsTr("Handheld, 2001"), art: "art/consoles/gba.png", small: "art/consoles/gba-small.png", cover: 1.0, ready: false },
        { id: "n64", name: "Nintendo 64", label: "N64", about: qsTr("Home console, 1996"), art: "art/consoles/n64.png", small: "art/consoles/n64-small.png", cover: 1.37, ready: false }
    ]
    readonly property var ready: list.filter(c => c.ready)
    function find(id) { return list.find(c => c.id === id) || null }
}
