// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// One screenshot, large, with what can be done with it.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Nukora
import NukoraStyle

Popup {
    id: viewer
    property ScreenshotModel shots: null
    property var shot: ({})
    function show(which) { shot = which; open() }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? parent.width * 0.9 : 800
    height: parent ? parent.height * 0.9 : 600
    modal: true
    focus: true
    onOpened: copy.forceActiveFocus(Qt.TabFocusReason)
    contentItem: ColumnLayout {
        spacing: Theme.spaceM
        Image {
            Layout.fillWidth: true
            Layout.fillHeight: true
            source: viewer.visible ? viewer.shot.url || "" : ""
            fillMode: Image.PreserveAspectFit
            smooth: false  // pixels stay pixels
        }
        RowLayout {
            spacing: Theme.spaceS
            Column {
                Layout.fillWidth: true
                spacing: 2
                Label { width: parent.width; text: viewer.shot.title || ""; font.weight: Font.DemiBold; elide: Text.ElideRight }
                Label { text: viewer.shot.timeText || ""; font.pixelSize: Theme.caption; color: Theme.textSecondary }
            }
            Button {
                id: copy
                icon.name: copied.running ? "check" : "copy"
                text: copied.running ? qsTr("Copied") : qsTr("Copy")
                onClicked: if (viewer.shots.copyImage(viewer.shot.path)) copied.restart()
                Timer { id: copied; interval: 1500 }
            }
            Button { icon.name: "folder-open"; text: viewer.width > 720 ? qsTr("Show in folder") : ""; onClicked: Qt.openUrlExternally(viewer.shots.folderUrl(viewer.shot.path)) }
            Button { icon.name: "trash-2"; text: viewer.width > 720 ? qsTr("Delete") : ""; onClicked: { viewer.shots.remove(viewer.shot.path); viewer.close() } }
            Button { icon.name: "x"; onClicked: viewer.close() }
        }
    }
}
