// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// What the gamepad's buttons do here: [{button, text}]. Shown while a gamepad is in use.
import QtQuick
import NukoraStyle

Rectangle {
    id: bar
    property var hints: []
    implicitHeight: 38
    color: Theme.elevated
    Rectangle { width: parent.width; height: 1; color: Theme.border }
    Row {
        anchors.right: parent.right
        anchors.rightMargin: Theme.spaceXl
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.spaceXl
        Repeater {
            model: bar.hints
            delegate: Row {
                required property var modelData
                spacing: 8
                PadGlyph { anchors.verticalCenter: parent.verticalCenter; button: modelData.button }
                Label { anchors.verticalCenter: parent.verticalCenter; text: modelData.text; font.pixelSize: Theme.small; color: Theme.textSecondary }
            }
        }
    }
}
