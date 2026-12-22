// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// The keyboard's and the gamepad's focus: a thin ring just outside its parent.
import QtQuick

Rectangle {
    property bool shown: parent.visualFocus === true
    anchors.fill: parent
    anchors.margins: -3
    radius: (parent.background && parent.background.radius !== undefined ? parent.background.radius : Theme.radiusButton) + 3
    color: "transparent"
    border.width: 2
    border.color: Theme.brandHighlight
    visible: shown
}
