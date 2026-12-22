// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// The end of a race (or of a run that was watched): its time and what to do next.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Nukora
import NukoraStyle

Dialog {
    id: dialog

    required property Backend backend
    readonly property Race race: backend.race
    readonly property var outcome: race.result
    readonly property bool watched: race.state === Race.Watched
    property var next: null

    function choose(what) { next = what; close() }

    title: watched ? qsTr("The run ends here") : qsTr("Finished")
    modal: true
    closePolicy: Popup.NoAutoClose
    width: Math.min(480, parent ? parent.width - 32 : 440)
    onAboutToShow: next = null
    onOpened: done.forceActiveFocus(Qt.TabFocusReason)
    onClosed: { const what = next; next = null; if (what) what(); else if (race.state === Race.Finished || race.state === Race.Watched) race.leave() }

    component Fact: RowLayout {
        property string label
        property string value
        Layout.fillWidth: true
        visible: value !== ""
        spacing: Theme.spaceL
        Label { text: parent.label; color: Theme.textSecondary }
        Label { Layout.fillWidth: true; horizontalAlignment: Text.AlignRight; text: parent.value; font.weight: Font.Medium; elide: Text.ElideMiddle }
    }

    contentItem: ColumnLayout {
        spacing: Theme.spaceS
        Label {
            objectName: "resultTime"
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: dialog.outcome.time || ""
            font.family: Theme.monoFont
            font.pixelSize: 40
            font.weight: Font.DemiBold
        }
        Label {
            Layout.fillWidth: true
            Layout.bottomMargin: Theme.spaceM
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            font.weight: Font.DemiBold
            color: dialog.watched ? (dialog.outcome.matched ? Theme.ahead : Theme.danger)
                                  : dialog.outcome.newBest || dialog.outcome.first ? Theme.ahead : Theme.textSecondary
            text: dialog.watched ? (dialog.outcome.matched ? qsTr("The replay is identical to the run") : qsTr("The replay does not match the run"))
                : dialog.outcome.first ? qsTr("Your first finished run")
                : dialog.outcome.newBest ? qsTr("New best! %1 on the old one").arg(dialog.outcome.delta)
                : qsTr("%1 on your best").arg(dialog.outcome.delta || "")
        }
        Fact { label: qsTr("Runner"); value: dialog.watched ? dialog.outcome.runner || "" : "" }
        Fact { label: qsTr("Best so far"); value: dialog.watched ? "" : dialog.outcome.best || "" }
        Fact { label: qsTr("Real time"); value: dialog.outcome.real || "" }
        Fact { label: qsTr("Pauses"); value: dialog.outcome.pauses > 0 ? qsTr("%1, for %2").arg(dialog.outcome.pauses).arg(dialog.outcome.paused) : qsTr("None") }
        Fact { label: qsTr("Run file"); value: dialog.watched ? "" : dialog.outcome.saved ? dialog.outcome.file || "" : qsTr("Could not be saved") }
        Button {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: Theme.spaceS
            visible: !dialog.watched
            flat: true
            objectName: "carryOnButton"
            text: qsTr("That wasn't the finish: keep going")
            onClicked: dialog.choose(() => dialog.race.carryOn())
        }
        RowLayout {
            Layout.topMargin: Theme.spaceS
            spacing: Theme.spaceS
            Button { visible: !dialog.watched; icon.name: "folder-open"; text: qsTr("Show the file"); enabled: !!dialog.outcome.saved; onClicked: Qt.openUrlExternally(dialog.outcome.folder) }
            Item { Layout.fillWidth: true }
            Button { objectName: "raceAgainButton"; visible: !dialog.watched; text: qsTr("Race again"); onClicked: dialog.choose(() => dialog.race.again()) }
            Button { id: done; objectName: "raceDoneButton"; focus: true; highlighted: true; text: qsTr("Done"); onClicked: dialog.close() }
        }
    }
}
