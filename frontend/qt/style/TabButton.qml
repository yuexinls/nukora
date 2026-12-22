// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Templates as T

T.TabButton {
    id: control
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: Theme.controlHeight - 6
    leftPadding: 14
    rightPadding: 14
    font.pixelSize: Theme.small
    font.weight: Font.Medium
    hoverEnabled: true
    Keys.onReturnPressed: T.TabBar.tabBar.setCurrentIndex(T.TabBar.index)
    contentItem: Label {
        text: control.text
        font: control.font
        color: control.checked ? Theme.text : Theme.textSecondary
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
    background: Rectangle {
        radius: 7
        color: control.checked ? Theme.elevatedHover : control.hovered ? Theme.elevated : Theme.clear(Theme.elevated)
        Behavior on color { ColorAnimation { duration: Theme.fast } }
    }
    FocusRing {}
}
