// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Templates as T

T.Switch {
    id: control
    implicitWidth: 44
    implicitHeight: 28
    hoverEnabled: true
    Keys.onReturnPressed: { toggle(); toggled() }
    Keys.onEnterPressed: { toggle(); toggled() }

    indicator: Rectangle {
        y: (control.height - height) / 2
        width: 44
        height: 24
        radius: 12
        opacity: control.enabled ? 1 : 0.5
        color: control.checked ? Theme.brand : Theme.elevatedHover
        border.width: control.checked ? 0 : 1
        border.color: control.hovered ? Theme.brand : Theme.border
        Behavior on color { ColorAnimation { duration: Theme.fast } }
        Rectangle {
            x: control.checked ? parent.width - width - 3 : 3
            y: 3
            width: 18
            height: 18
            radius: 9
            color: control.checked ? Theme.brandInk : Theme.textSecondary
            Behavior on x { NumberAnimation { duration: Theme.fast; easing.type: Theme.easing } }
        }
    }
    background: Rectangle { color: "transparent"; radius: 12 }
    FocusRing {}
}
