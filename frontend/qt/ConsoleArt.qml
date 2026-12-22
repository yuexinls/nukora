// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// A console's picture, or its initials where there is no picture yet.
import QtQuick
import NukoraStyle

Item {
    id: art
    required property var console_
    Image {
        id: picture
        anchors.fill: parent
        source: art.console_.art
        // (In steps, so that resizing the window does not reload it all the time.)
        readonly property int size: Math.ceil(Math.max(width, height) * Screen.devicePixelRatio / 80) * 80
        sourceSize: Qt.size(size, size)
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        mipmap: true
    }
    Heading {
        anchors.centerIn: parent
        visible: art.console_.art === ""
        text: art.console_.label
        font.pixelSize: Math.max(12, Math.min(parent.width * 0.3, parent.height * 0.5))
        color: Theme.textSecondary
    }
}
