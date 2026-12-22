// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// The mouse on a game in the library's grid or list: a click opens its page,
// a double-click plays it, a right-click opens its menu.
import QtQuick

MouseArea {
    id: mouse
    required property var page_
    required property int index
    required property string hash
    required property string path
    readonly property bool hovered: containsMouse
    hoverEnabled: true
    acceptedButtons: Qt.LeftButton | Qt.RightButton
    cursorShape: Qt.PointingHandCursor
    onPressed: { page_.view.forceActiveFocus(); page_.select(index) }
    onClicked: (event) => {
        if (event.button === Qt.RightButton) page_.menuFor(hash)
        else page_.openByClick(hash)
    }
}
