// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// keys: the entry's shortcut, shown at the right (the shortcuts themselves are
// Main.qml's, so they work while the menus are closed).
import QtQuick
import QtQuick.Templates as T

T.MenuItem {
    id: control
    property string keys
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: visible ? 34 : 0
    leftPadding: 12
    rightPadding: 12
    font.pixelSize: Theme.body
    contentItem: Item {
        implicitWidth: name.implicitWidth + (control.keys !== "" ? hint.implicitWidth + 40 : 28)
        Label {
            id: name
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - (hint.visible ? hint.width + 16 : 20)
            elide: Text.ElideRight
            text: control.text
            font: control.font
        }
        Label {
            id: hint
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            visible: text !== ""
            text: control.keys
            font.pixelSize: Theme.caption
            color: control.enabled ? Theme.textSecondary : Theme.textDisabled
        }
    }
    indicator: Icon {
        x: control.width - width - 12 - (hint.visible ? hint.width + 12 : 0)
        y: (control.height - height) / 2
        visible: control.checkable && control.checked
        icon: "check"
        size: 15
        color: Theme.brandHighlight
    }
    arrow: Icon {
        x: control.width - width - 10
        y: (control.height - height) / 2
        visible: control.subMenu !== null
        icon: "chevron-right"
        size: 15
    }
    background: Rectangle {
        radius: 6
        color: control.highlighted ? Theme.elevatedHover : "transparent"
    }
}
