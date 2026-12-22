// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// Nukora's look in one place: colours, type, spacing, corner radii, motion.
// Everything in the interface takes its values from here.
pragma Singleton
import QtQuick

QtObject {
    // Surfaces, darkest first. Depth comes from these small steps, not from shadows.
    readonly property color background: "#151116"       // the window
    readonly property color surface: "#201920"          // cards, panels
    readonly property color surfaceHover: "#281F27"     // (between the two: a card under the pointer)
    readonly property color elevated: "#2D222B"         // bars, selected panels, menus
    readonly property color elevatedHover: "#3A2C37"    // (an elevated control under the pointer)
    readonly property color elevatedPressed: "#473643"  // (one step more: held down, or chosen and under the pointer)
    readonly property color border: "#493640"
    readonly property color borderSubtle: "#30252E"     // (inside a panel, where the full border is too loud)

    readonly property color text: "#F5EAF0"
    readonly property color textSecondary: "#BBAAB4"
    readonly property color textDisabled: "#7F707A"

    readonly property color brand: "#D87991"            // primary actions, the selected thing
    readonly property color brandHighlight: "#FCA1B8"   // hover, focus
    readonly property color brandAccent: "#EBF3F9"      // the cool one: rare
    readonly property color wine: "#68031C"             // decoration
    readonly property color brandInk: "#1C0F15"          // text on brand
    readonly property color danger: "#FF8A8A"
    readonly property color ahead: "#8FD9A8"            // (a race: faster than the best run)
    readonly property color scrim: "#B80D0A0E"          // behind a dialog

    // A colour, invisible: what a control without a surface of its own fades from.
    // ("transparent" is invisible black: a fade from it shows a dark flash.)
    function clear(c) { return Qt.rgba(c.r, c.g, c.b, 0) }

    readonly property string uiFont: "Inter"
    readonly property string headingFont: "Manrope"
    readonly property string monoFont: Qt.platform.os === "windows" ? "Consolas" : "monospace"
    // Pixel sizes.
    readonly property int display: 28
    readonly property int heading: 20
    readonly property int title: 16
    readonly property int body: 14
    readonly property int small: 13
    readonly property int caption: 12

    readonly property int radiusCard: 12
    readonly property int radiusButton: 10
    readonly property int radiusInput: 8

    readonly property int spaceXs: 4
    readonly property int spaceS: 8
    readonly property int spaceM: 12
    readonly property int spaceL: 16
    readonly property int spaceXl: 24
    readonly property int controlHeight: 38

    readonly property int fast: 140
    readonly property int normal: 180
    readonly property int slow: 200
    readonly property int easing: Easing.OutCubic
}
