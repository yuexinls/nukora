// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Templates as T

T.ItemDelegate {
    id: control
    property int iconSize: 18
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: Math.max(40, implicitContentHeight + topPadding + bottomPadding)
    leftPadding: 12
    rightPadding: 12
    spacing: 12
    font.pixelSize: Theme.body
    font.weight: Font.Medium
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus  // (Qt's own have none: a gamepad must reach them)
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
    readonly property color ink: !enabled ? Theme.textDisabled : highlighted ? Theme.text
                                 : hovered || visualFocus ? Theme.text : Theme.textSecondary
    contentItem: Row {
        spacing: control.spacing
        Icon {
            anchors.verticalCenter: parent.verticalCenter
            visible: icon !== ""
            icon: control.icon.name
            size: control.iconSize
            color: control.enabled && control.highlighted ? Theme.brandHighlight : control.ink
        }
        Label {
            anchors.verticalCenter: parent.verticalCenter
            text: control.text
            font: control.font
            color: control.ink
            elide: Text.ElideRight
        }
    }
    background: Rectangle {
        radius: Theme.radiusInput
        color: control.highlighted ? Theme.elevated : control.hovered || control.down ? Theme.surfaceHover : Theme.clear(Theme.surfaceHover)
        Behavior on color { ColorAnimation { duration: Theme.fast } }
    }
    FocusRing { anchors.margins: 0; radius: Theme.radiusInput }
}
