// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Templates as T

T.CheckBox {
    id: control
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: Math.max(28, implicitContentHeight + topPadding + bottomPadding)
    padding: 4
    spacing: 10
    font.pixelSize: Theme.body
    hoverEnabled: true
    Keys.onReturnPressed: { toggle(); toggled() }
    Keys.onEnterPressed: { toggle(); toggled() }

    indicator: Rectangle {
        x: control.leftPadding
        y: (control.height - height) / 2
        implicitWidth: 20
        implicitHeight: 20
        radius: 6
        color: control.checked ? (control.enabled ? Theme.brand : Theme.border) : Theme.background
        border.width: control.checked ? 0 : 1
        border.color: control.hovered ? Theme.brand : Theme.border
        Behavior on color { ColorAnimation { duration: Theme.fast } }
        Icon {
            anchors.centerIn: parent
            visible: control.checked
            icon: "check"
            size: 14
            color: Theme.brandInk
        }
    }
    contentItem: Label {
        leftPadding: control.indicator.width + control.spacing
        text: control.text
        font: control.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    background: Rectangle { color: "transparent"; radius: Theme.radiusInput }
    FocusRing {  // around the box itself: the text may be long, or missing
        parent: control.indicator
        shown: control.visualFocus
        radius: 9
    }
}
