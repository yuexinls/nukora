// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Templates as T

T.Menu {
    id: control
    implicitWidth: Math.max(220, contentWidth + leftPadding + rightPadding)
    implicitHeight: contentHeight + topPadding + bottomPadding
    padding: 6
    margins: 6
    overlap: 4
    delegate: MenuItem {}
    contentItem: ListView {
        implicitHeight: contentHeight
        // The widest entry sets the menu's width.
        implicitWidth: {
            let w = 0
            for (let i = 0; i < count; ++i) { const item = itemAtIndex(i); if (item) w = Math.max(w, item.implicitWidth) }
            return w
        }
        model: control.contentModel
        interactive: control.parent && contentHeight > control.availableHeight
        clip: interactive
        currentIndex: control.currentIndex
        highlightMoveDuration: 0
        T.ScrollBar.vertical: ScrollBar {}
    }
    background: Rectangle {
        radius: Theme.radiusButton
        color: Theme.elevated
        border.color: Theme.border
    }
    T.Overlay.modal: Rectangle { color: "transparent" }
    T.Overlay.modeless: Rectangle { color: "transparent" }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fast; easing.type: Theme.easing } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.fast; easing.type: Theme.easing } }
}
