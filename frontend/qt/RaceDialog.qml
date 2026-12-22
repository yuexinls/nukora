// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// Before a race: the rules, the runner, the game's parts, the runs so far, and
// checking or watching anybody's run of this game.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Nukora
import NukoraStyle

Dialog {
    id: dialog

    required property Backend backend
    property Settings settings: null
    readonly property Race race: backend.race
    property string game: ""      // its file
    property string hash: ""      // (the parts are remembered by it)
    property string system: ""
    property string gameTitle: ""
    property var parts: []
    property var runs: []
    property bool starting: false  // (closing to a race: the focus goes to the game)
    readonly property var verdict: race.checkResult
    readonly property bool judged: verdict.valid !== undefined

    function show(game, hash, system, title) {
        dialog.game = game
        dialog.hash = hash
        dialog.system = system
        dialog.gameTitle = title
        const saved = settings ? settings.value("raceParts/" + hash, []) : []
        parts = saved ? [].concat(saved).filter(p => p !== "") : []
        runner.text = settings ? settings.value("race/runner", "") : ""
        runs = race.runs(game, system)
        race.clearCheck()
        starting = false
        open()
    }
    function setPart(i, name) { parts[i] = name }  // (without a new list: the field keeps its focus)
    function addPart() {
        parts = parts.concat([""])
        Qt.callLater(() => { const field = partRows.itemAt(parts.length - 1); if (field) field.edit() })
    }
    function removePart(i) { const p = parts.slice(); p.splice(i, 1); parts = p; addButton.forceActiveFocus(Qt.TabFocusReason) }
    function keep() {
        if (!settings) return
        settings.setValue("raceParts/" + hash, parts.map(p => p.trim()).filter(p => p !== ""))
        settings.setValue("race/runner", runner.text.trim())
    }
    function start() {
        keep()
        starting = true
        close()
        race.start(game, parts, runner.text)
    }

    title: qsTr("Race: %1").arg(gameTitle)
    modal: true
    onOpened: startButton.forceActiveFocus(Qt.TabFocusReason)
    onAboutToHide: { keep(); race.cancelCheck() }

    component Title: Heading { font.pixelSize: Theme.title; Layout.topMargin: Theme.spaceM }
    component Note: Label { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSecondary; font.pixelSize: Theme.small; lineHeight: 1.2 }

    contentItem: ColumnLayout {
        spacing: Theme.spaceM
        Flickable {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: body.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}

            ColumnLayout {
                id: body
                x: 4  // (room for the buttons' edges and focus rings)
                width: scroll.width - 18
                spacing: Theme.spaceS

                Note {
                    text: qsTr("From power-on to the finish, recorded so that anyone with the game can check it. The game starts with a blank save (yours is left alone) and standard console settings, so without the Super Game Boy or a start-up program. Save states, fast-forward, cheats and mods are off. Pauses are allowed and counted. Colors, sound and screen effects are up to you.")
                }

                Title { text: qsTr("Parts of the game") }
                Note { text: qsTr("Bosses, levels, whatever you want to time. The end of the last one is the finish. Leave this empty to mark parts as you go.") }
                Repeater {
                    id: partRows
                    model: dialog.parts
                    delegate: RowLayout {
                        id: partRow
                        required property var modelData
                        required property int index
                        function edit() { field.forceActiveFocus(Qt.TabFocusReason) }
                        Layout.fillWidth: true
                        spacing: Theme.spaceS
                        Label { Layout.preferredWidth: 22; horizontalAlignment: Text.AlignRight; text: partRow.index + 1; color: Theme.textDisabled }
                        TextField {
                            id: field
                            objectName: "racePart" + partRow.index
                            Layout.fillWidth: true
                            maximumLength: 60
                            text: partRow.modelData
                            placeholderText: partRow.index === dialog.parts.length - 1 ? qsTr("The last part, ending at the finish") : qsTr("Name")
                            onTextEdited: dialog.setPart(partRow.index, text)
                            onAccepted: dialog.addPart()
                        }
                        ToolButton { icon.name: "trash-2"; onClicked: dialog.removePart(partRow.index); ToolTip.visible: hovered; ToolTip.delay: 600; ToolTip.text: qsTr("Remove") }
                    }
                }
                RowLayout {
                    spacing: Theme.spaceS
                    Button { id: addButton; objectName: "addPartButton"; icon.name: "plus"; text: qsTr("Add a part"); enabled: dialog.parts.length < 100; onClicked: dialog.addPart() }
                    Button { flat: true; icon.name: "download"; text: qsTr("Take them from a LiveSplit file"); onClicked: splitsDialog.open() }
                }

                Title { text: qsTr("Runner") }
                TextField { id: runner; objectName: "runnerField"; Layout.fillWidth: true; Layout.maximumWidth: 320; maximumLength: 60; placeholderText: qsTr("Your name in the run file (optional)") }

                Title { text: qsTr("LiveSplit") }
                SettingRow {
                    readonly property LiveSplit live: dialog.race.liveSplit
                    name: qsTr("Run my LiveSplit along")
                    note: !live.on ? qsTr("Your own LiveSplit starts, splits and finishes with the race, and shows the exact game time. Open the splits you want there first, with as many segments as there are parts here.")
                        : live.connected ? qsTr("Connected.")
                        : Qt.platform.os === "windows" ? qsTr("Looking for LiveSplit: open it, and it connects by itself.")
                                                       : qsTr("Looking for LiveSplit: open it, then right-click it > Control > Start TCP Server.")
                    Switch { objectName: "liveSplitSwitch"; checked: dialog.race.liveSplit.on; onToggled: dialog.race.liveSplit.on = checked }
                }

                Title { text: qsTr("Your runs") }
                Note { visible: dialog.runs.length === 0; text: qsTr("None yet. Every finished race is saved here.") }
                Repeater {
                    model: dialog.runs.slice(0, 20)
                    delegate: RowLayout {
                        id: run
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: Theme.spaceS
                        Icon { icon: run.modelData.best ? "trophy" : "timer"; size: 16; color: run.modelData.best ? Theme.brandHighlight : Theme.textDisabled }
                        Label { text: run.modelData.time; font.family: Theme.monoFont; font.weight: run.modelData.best ? Font.DemiBold : Font.Normal }
                        Label { Layout.fillWidth: true; text: run.modelData.date; color: Theme.textSecondary; font.pixelSize: Theme.small; elide: Text.ElideRight }
                        Button { flat: true; icon.name: "eye"; text: qsTr("Watch"); onClicked: dialog.watch(run.modelData.url) }
                        Button { flat: true; icon.name: "circle-check"; text: qsTr("Check"); onClicked: dialog.check(run.modelData.url) }
                    }
                }

                Title { text: qsTr("Check someone's run") }
                Note { text: qsTr("Nukora replays the run file on this game and says whether it follows the rules and really gives its time. It can't tell who pressed the buttons, or whether the game was really over: watch the end for that.") }
                RowLayout {
                    spacing: Theme.spaceS
                    Button { objectName: "checkRunButton"; icon.name: "folder-open"; text: qsTr("Choose a run file"); enabled: !dialog.race.checking; onClicked: fileDialog.open() }
                    Button { visible: dialog.race.checking; flat: true; text: qsTr("Stop checking"); onClicked: dialog.race.cancelCheck() }
                }
                Rectangle {
                    visible: dialog.race.checking
                    Layout.fillWidth: true
                    implicitHeight: 6
                    radius: 3
                    color: Theme.elevatedHover
                    Rectangle { width: parent.width * dialog.race.checkProgress; height: parent.height; radius: 3; color: Theme.brand }
                }
                Rectangle {
                    id: card
                    objectName: "verdictCard"
                    visible: dialog.judged
                    Layout.fillWidth: true
                    implicitHeight: words.implicitHeight + 2 * Theme.spaceL
                    radius: Theme.radiusCard
                    color: Theme.elevated
                    border.color: dialog.verdict.valid ? Theme.ahead : Theme.danger
                    ColumnLayout {
                        id: words
                        x: Theme.spaceL
                        y: Theme.spaceL
                        width: parent.width - 2 * Theme.spaceL
                        spacing: 6
                        RowLayout {
                            spacing: Theme.spaceS
                            Icon { icon: dialog.verdict.valid ? "circle-check" : "circle-alert"; color: dialog.verdict.valid ? Theme.ahead : Theme.danger }
                            Label { Layout.fillWidth: true; font.weight: Font.DemiBold; text: dialog.verdict.valid ? qsTr("Valid: %1").arg(dialog.verdict.time) : qsTr("Not valid"); wrapMode: Text.WordWrap }
                        }
                        Repeater { model: dialog.verdict.problems || []; delegate: Note { required property string modelData; text: modelData; color: Theme.text } }
                        Note {
                            visible: !!dialog.verdict.time
                            text: [dialog.verdict.runner ? qsTr("By %1").arg(dialog.verdict.runner) : "", dialog.verdict.date,
                                   qsTr("real time %1, as the runner's computer measured it").arg(dialog.verdict.real),
                                   !dialog.verdict.pauses ? qsTr("no pauses") : dialog.verdict.pauses === 1 ? qsTr("1 pause") : qsTr("%1 pauses").arg(dialog.verdict.pauses)].filter(t => t).join(", ")
                        }
                        Button { visible: !!dialog.verdict.time; flat: true; icon.name: "eye"; text: qsTr("Watch it"); onClicked: dialog.watch(dialog.verdict.url) }
                    }
                }
                Item { implicitHeight: 4 }
            }
        }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.borderSubtle }
        RowLayout {
            Item { Layout.fillWidth: true }
            Button { id: startButton; objectName: "startRaceButton"; focus: true; highlighted: true; icon.name: "flag"; text: qsTr("Start the race"); onClicked: dialog.start() }
        }
    }

    function check(url) {
        race.check(url, game)
        toEnd.restart()
    }
    function watch(url) {
        keep()
        starting = true
        close()
        race.watch(url, game)
    }
    onJudgedChanged: if (judged) toEnd.restart()
    Timer { id: toEnd; interval: 60; onTriggered: scroll.contentY = Math.max(0, scroll.contentHeight - scroll.height) }  // (once laid out)

    FileDialog {
        id: splitsDialog
        title: qsTr("Choose a LiveSplit splits file")
        nameFilters: [qsTr("LiveSplit splits (*.lss)"), qsTr("All files (*)")]
        onAccepted: { const names = dialog.race.partsFromSplits(selectedFile); if (names.length > 0) dialog.parts = names }
    }
    FileDialog {
        id: fileDialog
        title: qsTr("Choose a run file")
        nameFilters: [qsTr("Nukora recordings (*.nkr)"), qsTr("All files (*)")]
        onAccepted: dialog.check(selectedFile)
    }
}
