// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Templates as T

T.Slider {
    id: control
    implicitWidth: 200
    implicitHeight: 28
    padding: 6
    hoverEnabled: true
    background: Rectangle {
        x: control.leftPadding
        y: (control.height - height) / 2
        width: control.availableWidth
        height: 4
        radius: 2
        color: Theme.elevatedHover
        Rectangle {
            width: control.visualPosition * parent.width
            height: parent.height
            radius: 2
            color: Theme.brand
        }
    }
    handle: Rectangle {
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: (control.height - height) / 2
        implicitWidth: 16
        implicitHeight: 16
        radius: 8
        color: control.pressed || control.hovered ? Theme.brandHighlight : Theme.text
        FocusRing { shown: control.visualFocus; radius: 11 }
    }
}
