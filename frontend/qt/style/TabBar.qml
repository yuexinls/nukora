// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// A segmented control: a few choices side by side.
import QtQuick
import QtQuick.Templates as T

T.TabBar {
    id: control
    implicitWidth: contentWidth + leftPadding + rightPadding
    implicitHeight: Theme.controlHeight
    padding: 3
    spacing: 2
    contentItem: ListView {
        model: control.contentModel
        currentIndex: control.currentIndex
        spacing: control.spacing
        orientation: ListView.Horizontal
        boundsBehavior: Flickable.StopAtBounds
        interactive: false
    }
    background: Rectangle {
        radius: Theme.radiusButton
        color: Theme.surface
        border.color: Theme.border
    }
}
