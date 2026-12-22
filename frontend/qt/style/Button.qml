// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// highlighted: the primary action (brand pink). flat: no surface until hovered.
// icon.name: one of icons/.
import QtQuick
import QtQuick.Templates as T

T.Button {
    id: control
    property int iconSize: 17

    implicitWidth: Math.max(implicitBackgroundWidth, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Theme.controlHeight
    leftPadding: text === "" ? 10 : 16
    rightPadding: leftPadding
    spacing: 8
    font.weight: Font.Medium
    font.pixelSize: Theme.body
    hoverEnabled: true
    Keys.onReturnPressed: activate()
    Keys.onEnterPressed: activate()
    function activate() { if (checkable) { toggle(); toggled() } clicked() }

    readonly property color ink: !enabled ? Theme.textDisabled : highlighted ? Theme.brandInk
                                 : checked ? Theme.brandHighlight : Theme.text

    contentItem: Item {
        // (Added up here, not the Row's: that one waits for the next frame.)
        readonly property bool both: control.icon.name !== "" && control.text !== ""
        implicitWidth: (control.icon.name !== "" ? control.iconSize : 0) + (both ? control.spacing : 0)
                       + (control.text !== "" ? Math.ceil(name.implicitWidth) : 0)
        implicitHeight: Math.max(control.iconSize, name.implicitHeight)
        Row {
            id: row
            anchors.centerIn: parent
            spacing: control.spacing
            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: icon !== ""
                icon: control.icon.name
                size: control.iconSize
                color: control.ink
            }
            Label {
                id: name
                anchors.verticalCenter: parent.verticalCenter
                visible: text !== ""
                text: control.text
                font: control.font
                color: control.ink
            }
        }
    }
    background: Rectangle {
        implicitWidth: Theme.controlHeight
        radius: Theme.radiusButton
        border.width: control.flat || control.highlighted ? 0 : 1
        border.color: control.checked ? Theme.brand : Theme.border
        color: {
            if (control.highlighted)
                return !control.enabled ? Theme.elevated : control.hovered || control.down ? Theme.brandHighlight : Theme.brand
            if (control.down) return Theme.elevatedPressed
            if (control.hovered) return Theme.elevatedHover  // (visible on the elevated bars too)
            return control.flat ? Theme.clear(Theme.elevatedHover) : Theme.elevated
        }
        Behavior on color { ColorAnimation { duration: Theme.fast } }
    }
    FocusRing {}
}
