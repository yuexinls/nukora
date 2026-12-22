// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// A quiet icon (or short text) button.
import QtQuick
import QtQuick.Templates as T

T.ToolButton {
    id: control
    property int iconSize: 18

    implicitWidth: Math.max(implicitHeight, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: 34
    padding: 8
    leftPadding: text === "" ? 8 : 12
    rightPadding: leftPadding
    spacing: 8
    font.weight: Font.Medium
    font.pixelSize: Theme.small
    hoverEnabled: true
    Keys.onReturnPressed: activate()
    Keys.onEnterPressed: activate()
    function activate() { if (checkable) { toggle(); toggled() } clicked() }

    readonly property color ink: !enabled ? Theme.textDisabled : checked ? Theme.brandHighlight
                                 : hovered ? Theme.text : Theme.textSecondary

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
        radius: Theme.radiusInput
        color: control.down || (control.checked && control.hovered) ? Theme.elevatedPressed
               : control.checked || control.hovered ? Theme.elevatedHover : Theme.clear(Theme.elevatedHover)
        Behavior on color { ColorAnimation { duration: Theme.fast } }
    }
    FocusRing {}
}
