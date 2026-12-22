// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// Beside the game during a race, or while a run is watched: its parts, the
// time, the clock on the wall, and the controller if it is shown.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Nukora
import NukoraStyle

Rectangle {
    id: panel

    required property Backend backend
    property int showController: 0
    readonly property Race race: backend.race
    readonly property bool watching: race.state === Race.Watching || race.state === Race.Watched
    color: Theme.background
    Rectangle { width: 1; height: parent.height; color: Theme.border }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spaceL
        spacing: Theme.spaceM

        Column {
            Layout.fillWidth: true
            spacing: 2
            Label { width: parent.width; text: panel.watching ? qsTr("Watching a run") : qsTr("Race"); color: Theme.brandHighlight; font.pixelSize: Theme.caption; font.weight: Font.DemiBold }
            Heading { width: parent.width; text: panel.backend.gameName; font.pixelSize: 15; elide: Text.ElideRight; maximumLineCount: 2; wrapMode: Text.WordWrap }
            Label { width: parent.width; visible: text !== ""; text: panel.watching ? panel.race.result.runner || "" : ""; color: Theme.textSecondary; font.pixelSize: Theme.small; elide: Text.ElideRight }
        }

        ListView {
            id: parts
            objectName: "raceParts"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 34
            clip: true
            interactive: contentHeight > height
            boundsBehavior: Flickable.StopAtBounds
            model: panel.race.parts
            // (A new list each time: keep the part being played in sight.)
            readonly property int now: model.findIndex(p => p.current)
            onModelChanged: Qt.callLater(() => { if (count > 0) parts.positionViewAtIndex(now >= 0 ? Math.min(count - 1, now + 2) : count - 1, ListView.Contain) })
            delegate: Rectangle {
                id: part
                required property var modelData
                width: ListView.view.width
                height: 34
                radius: Theme.radiusInput
                color: modelData.current ? Theme.elevated : Theme.clear(Theme.elevated)
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 8
                    Label { Layout.fillWidth: true; text: part.modelData.name; elide: Text.ElideRight; font.pixelSize: Theme.small; font.weight: part.modelData.current ? Font.DemiBold : Font.Normal; color: part.modelData.done || part.modelData.current ? Theme.text : Theme.textSecondary }
                    Label {
                        readonly property string late: part.modelData.current ? panel.race.lateBy : ""
                        visible: text !== ""
                        text: part.modelData.done ? part.modelData.delta : late
                        color: part.modelData.done && part.modelData.ahead ? Theme.ahead : Theme.danger
                        font.family: Theme.monoFont
                        font.pixelSize: Theme.small
                    }
                    Label {
                        text: (part.modelData.time || part.modelData.best || "–").replace(/\.\d+$/, m => part.modelData.done ? m.slice(0, 2) : "")
                        color: part.modelData.done ? Theme.text : Theme.textDisabled
                        font.family: Theme.monoFont
                        font.pixelSize: Theme.small
                    }
                }
            }
        }

        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.borderSubtle }
        Column {
            Layout.fillWidth: true
            spacing: 2
            Label {
                objectName: "raceTime"
                width: parent.width
                horizontalAlignment: Text.AlignRight
                text: panel.backend.runTime
                font.family: Theme.monoFont
                font.pixelSize: 30
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 16
                font.weight: Font.DemiBold
                color: panel.race.lateBy !== "" ? Theme.danger : Theme.text
            }
            RowLayout {
                width: parent.width
                Label { Layout.fillWidth: true; elide: Text.ElideRight; text: panel.race.pauses === 0 ? qsTr("Real time") : panel.race.pauses === 1 ? qsTr("Real time, 1 pause") : qsTr("Real time, %1 pauses").arg(panel.race.pauses); color: Theme.textSecondary; font.pixelSize: Theme.caption }
                Label { text: panel.race.realTime.replace(/\.\d+$/, ""); color: Theme.textSecondary; font.family: Theme.monoFont; font.pixelSize: Theme.small }
            }
        }
        ControllerView {
            objectName: "racePad"
            visible: panel.showController > 0
            kind: panel.showController
            Layout.fillWidth: true
            Layout.preferredHeight: implicitHeight
            backend: panel.backend
        }
        Label {
            Layout.fillWidth: true
            visible: !panel.watching
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            color: Theme.textDisabled
            font.pixelSize: Theme.caption
            lineHeight: 1.2
            readonly property bool space: { panel.backend.bindingsRevision; return panel.backend.keyUnused("Space") }
            text: panel.race.named ? qsTr("%1 or right stick click: next part\nF2: undo   F3: finish").arg(space ? qsTr("Space") : "F1")
                                   : qsTr("F3: finish\n%1 or right stick click: mark a part   F2: undo").arg(space ? qsTr("Space") : "F1")
        }
    }
}
