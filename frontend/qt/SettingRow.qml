// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// One setting: its name, a line about it, and its control at the right.
import QtQuick
import QtQuick.Layouts
import NukoraStyle

Item {
    id: row
    property string name
    property string note
    default property alias control: holder.data
    Layout.fillWidth: true
    implicitHeight: Math.max(holder.childrenRect.height, words.implicitHeight) + 22
    Column {
        id: words
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width - holder.childrenRect.width - Theme.spaceXl
        spacing: 3
        Label { width: parent.width; text: row.name; font.weight: Font.Medium; wrapMode: Text.WordWrap; enabled: row.enabled }
        Label {
            width: parent.width
            visible: text !== ""
            text: row.note
            wrapMode: Text.WordWrap
            font.pixelSize: Theme.small
            lineHeight: 1.15
            color: row.enabled ? Theme.textSecondary : Theme.textDisabled
        }
    }
    Item {
        id: holder
        width: childrenRect.width
        height: childrenRect.height
        anchors.right: parent.right
        anchors.rightMargin: 4  // (room for the focus ring)
        anchors.verticalCenter: parent.verticalCenter
    }
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.borderSubtle }
}
