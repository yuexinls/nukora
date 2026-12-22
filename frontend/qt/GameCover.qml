// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// A game's box art, else its snapshot, else its name on a plain cover.
import QtQuick
import NukoraStyle

Item {
    id: cover
    property string boxart
    property string snapshot
    property string title
    property string system
    readonly property string picture: boxart !== "" ? boxart : snapshot

    Image {
        id: image
        anchors.fill: parent
        source: cover.picture
        // (Loaded at the size shown: a large library stays small in memory.)
        sourceSize.width: Math.ceil(width / 80) * 80 * (Screen.devicePixelRatio > 1 ? 2 : 1)
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        smooth: cover.boxart !== ""
        mipmap: false
        visible: status === Image.Ready
    }
    Rectangle {
        anchors.fill: parent
        visible: cover.picture === "" || image.status === Image.Error
        radius: 6
        color: Theme.elevated
        Rectangle { width: parent.width; height: 3; radius: 1; color: Theme.wine; anchors.bottom: parent.bottom; anchors.bottomMargin: 10 }
        Heading {
            anchors.fill: parent
            anchors.margins: 10
            anchors.bottomMargin: 20
            visible: parent.width > 80
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.Wrap
            elide: Text.ElideRight
            text: cover.title
            font.pixelSize: Theme.title
            color: Theme.textSecondary
        }
        Icon { anchors.centerIn: parent; visible: parent.width <= 80; icon: "gamepad-2" }
    }
}
