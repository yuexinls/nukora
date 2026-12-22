// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// A panel with its title and a close button at the top; buttons, if any, at the bottom.
import QtQuick
import QtQuick.Templates as T

T.Dialog {
    id: control
    implicitWidth: Math.max(implicitBackgroundWidth, contentWidth + leftPadding + rightPadding, implicitHeaderWidth, implicitFooterWidth)
    implicitHeight: Math.max(implicitBackgroundHeight, contentHeight + topPadding + bottomPadding
                             + (header && header.visible ? implicitHeaderHeight : 0) + (footer && footer.visible ? implicitFooterHeight : 0))
    padding: Theme.spaceXl
    topPadding: Theme.spaceS
    focus: true
    header: Item {
        implicitWidth: titleLabel.implicitWidth + 96
        implicitHeight: 60
        Heading {
            id: titleLabel
            x: Theme.spaceXl
            y: 4
            width: parent.width - 96
            height: parent.height - 4
            verticalAlignment: Text.AlignVCenter
            text: control.title
            elide: Text.ElideRight
        }
        ToolButton {
            anchors.right: parent.right
            anchors.rightMargin: Theme.spaceM
            anchors.verticalCenter: parent.verticalCenter
            icon.name: "x"
            focusPolicy: Qt.NoFocus
            onClicked: control.close()
        }
    }
    footer: DialogButtonBox { visible: count > 0 }
    background: Rectangle {
        radius: Theme.radiusCard
        color: Theme.surface
        border.color: Theme.border
    }
    T.Overlay.modal: Rectangle { color: Theme.scrim; Behavior on opacity { NumberAnimation { duration: Theme.normal } } }
    T.Overlay.modeless: Rectangle { color: "transparent" }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.normal; easing.type: Theme.easing } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.fast; easing.type: Theme.easing } }
}
