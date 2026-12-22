// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Templates as T

T.ComboBox {
    id: control
    implicitWidth: Math.max(130, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Theme.controlHeight
    leftPadding: 12
    rightPadding: 36
    font.pixelSize: Theme.body
    hoverEnabled: true
    // Return opens the list when it is let go: Qt chooses and closes on the
    // release, so a list opened by the press would be gone at once.
    property bool opening: false
    function openKey(event) {
        if (popup.visible) event.accepted = false  // (Qt's own: choose)
        else opening = !event.isAutoRepeat || opening
    }
    Keys.onReturnPressed: (event) => openKey(event)
    Keys.onEnterPressed: (event) => openKey(event)
    Keys.onReleased: (event) => {
        event.accepted = false
        if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && opening) { event.accepted = true; popup.open() }
        opening = false
    }

    contentItem: Label {
        text: control.displayText
        font: control.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    indicator: Icon {
        x: control.width - width - 12
        y: (control.height - height) / 2
        icon: "chevron-down"
        size: 16
    }
    background: Rectangle {
        radius: Theme.radiusInput
        color: control.hovered || control.popup.visible ? Theme.elevated : Theme.surface
        border.width: 1
        border.color: control.popup.visible ? Theme.brand : Theme.border
        Behavior on color { ColorAnimation { duration: Theme.fast } }
    }
    FocusRing {}

    delegate: T.ItemDelegate {
        id: choice
        required property var modelData
        required property int index
        width: ListView.view ? ListView.view.width : 0
        implicitHeight: 34
        leftPadding: 10
        rightPadding: 10
        highlighted: control.highlightedIndex === index
        contentItem: Label {
            text: control.textRole ? choice.modelData[control.textRole] : choice.modelData
            font.pixelSize: Theme.body
            font.weight: control.currentIndex === choice.index ? Font.Medium : Font.Normal
            color: control.currentIndex === choice.index ? Theme.brandHighlight : Theme.text
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: 6
            color: choice.highlighted ? Theme.elevatedHover : "transparent"
        }
    }
    popup: T.Popup {
        y: control.height + 4
        width: Math.max(control.width, 160)
        height: Math.min(contentItem.implicitHeight + 12, 320)
        padding: 6
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.delegateModel
            currentIndex: control.highlightedIndex
            highlightMoveDuration: 0
            T.ScrollBar.vertical: ScrollBar {}
        }
        background: Rectangle {
            radius: Theme.radiusButton
            color: Theme.elevated
            border.color: Theme.border
        }
    }
}
