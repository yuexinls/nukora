// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// A gamepad button by its place, the same on every make of gamepad: one of the
// four on the right ("south", "east", "west", "north"), or a name ("L R", "Start").
import QtQuick
import NukoraStyle

Item {
    id: glyph
    property string button
    readonly property var places: ({ north: [1, 0], west: [0, 1], east: [2, 1], south: [1, 2] })
    readonly property var place: places[button]
    implicitWidth: place ? 20 : name.implicitWidth + 12
    implicitHeight: 20
    Repeater {
        model: glyph.place ? [[1, 0], [0, 1], [2, 1], [1, 2]] : []
        delegate: Rectangle {
            required property var modelData
            readonly property bool lit: modelData[0] === glyph.place[0] && modelData[1] === glyph.place[1]
            x: modelData[0] * 7
            y: modelData[1] * 7
            width: 6
            height: 6
            radius: 3
            color: lit ? Theme.brandHighlight : Theme.textDisabled
        }
    }
    Rectangle {
        anchors.fill: parent
        visible: !glyph.place
        radius: 5
        color: "transparent"
        border.color: Theme.textDisabled
        Label {
            id: name
            anchors.centerIn: parent
            text: glyph.place ? "" : glyph.button
            font.pixelSize: 11
            font.weight: Font.DemiBold
            color: Theme.textSecondary
        }
    }
}
