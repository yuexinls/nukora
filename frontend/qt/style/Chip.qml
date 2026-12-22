// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// A small tag: a region, a revision, "In development".
import QtQuick

Rectangle {
    id: chip
    property alias text: label.text
    property color textColor: Theme.textSecondary
    implicitWidth: label.implicitWidth + 16
    implicitHeight: label.implicitHeight + 8
    radius: 6
    color: Theme.elevated
    Label {
        id: label
        anchors.centerIn: parent
        color: chip.textColor
        font.pixelSize: Theme.caption
        font.weight: Font.Medium
    }
}
