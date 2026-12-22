// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// A game's mods: IPS/BPS patches (translations, hacks, fixes) applied in this
// order whenever the game starts. Nukora keeps its own copy of each patch.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Nukora
import NukoraStyle

Dialog {
    id: dialog

    required property Backend backend
    required property Library library
    property string hash: ""
    property string gameTitle: ""
    property var mods: []
    readonly property bool running: hash !== "" && hash === backend.gameHash
    property bool changed: false

    function reload() {
        mods = hash !== "" ? library.mods(hash) : []
        list.show(mods.map(m => ({ id: m.id, text: m.name, enabled: m.enabled })))
    }

    title: qsTr("Mods for %1").arg(gameTitle)
    modal: true
    onAboutToShow: { reload(); error.text = ""; changed = false }
    Connections {
        target: dialog.library
        function onModsChanged(hash) { if (hash === dialog.hash) { dialog.reload(); dialog.changed = true } }
    }

    contentItem: ColumnLayout {
        spacing: Theme.spaceM
        OptionList {
            id: list
            objectName: "modList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: 220
            visible: dialog.mods.length > 0
            onToggled: (id, on) => dialog.library.setModEnabled(id, on)
            onEmptied: addButton.forceActiveFocus(Qt.TabFocusReason)
            actions: [
                { icon: "arrow-up", hint: qsTr("Apply it earlier"), enabled: (row) => row > 0, run: (id) => dialog.library.moveMod(id, -1) },
                { icon: "arrow-down", hint: qsTr("Apply it later"), enabled: (row) => row < dialog.mods.length - 1, run: (id) => dialog.library.moveMod(id, 1) },
                { icon: "trash-2", hint: qsTr("Remove"), run: (id) => dialog.library.removeMod(id) }
            ]
        }
        Label { visible: dialog.mods.length === 0; Layout.fillHeight: true; Layout.alignment: Qt.AlignTop; color: Theme.textSecondary; text: qsTr("No mods yet") }
        Label { id: error; visible: text !== ""; color: Theme.danger; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        RowLayout {
            Button { id: addButton; focus: true; icon.name: "plus"; text: qsTr("Add a patch"); onClicked: patchDialog.open() }
            Item { Layout.fillWidth: true }
            Button {
                visible: dialog.running && dialog.changed
                highlighted: true
                text: qsTr("Restart to apply")
                onClicked: { dialog.backend.restartGame(); dialog.changed = false; dialog.close() }
            }
        }
    }

    FileDialog {
        id: patchDialog
        title: qsTr("Add a patch")
        nameFilters: [qsTr("Patches (*.ips *.bps)"), qsTr("All files (*)")]
        onAccepted: error.text = dialog.library.addModUrl(dialog.hash, selectedFile)
    }
}
