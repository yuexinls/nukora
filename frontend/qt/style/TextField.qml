// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Templates as T

T.TextField {
    id: control
    property string iconName
    implicitWidth: Math.max(180, contentWidth + leftPadding + rightPadding)
    implicitHeight: Theme.controlHeight
    leftPadding: iconName !== "" ? 36 : 12
    rightPadding: 12
    verticalAlignment: TextInput.AlignVCenter
    font.pixelSize: Theme.body
    color: Theme.text
    placeholderTextColor: Theme.textDisabled
    selectionColor: Theme.brand
    selectedTextColor: Theme.brandInk
    selectByMouse: true

    Label {
        x: control.leftPadding
        width: control.width - control.leftPadding - control.rightPadding
        height: control.height
        text: control.placeholderText
        font: control.font
        color: control.placeholderTextColor
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        visible: !control.length && !control.preeditText
    }
    Icon {
        x: 11
        anchors.verticalCenter: parent.verticalCenter
        visible: control.iconName !== ""
        icon: control.iconName
        size: 16
    }
    background: Rectangle {
        radius: Theme.radiusInput
        color: Theme.surface
        border.width: 1
        border.color: control.activeFocus ? Theme.brand : control.hovered ? Theme.textDisabled : Theme.border
        Behavior on border.color { ColorAnimation { duration: Theme.fast } }
    }
}
