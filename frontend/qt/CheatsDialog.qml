// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// The running game's cheats: add a code (Game Genie letters or address:value),
// switch codes on and off, remove them. Changes apply at once; the list is
// kept per game in the library.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Nukora
import NukoraStyle

Dialog {
    id: dialog

    required property Backend backend
    required property Library library
    property var cheats: []

    function reload() {
        cheats = backend.gameHash !== "" ? library.cheats(backend.gameHash) : []
        list.show(cheats.map(c => ({ id: c.id, text: c.name !== "" ? c.name + "   \u2014   " + c.code : c.code, enabled: c.enabled })))
    }
    function add() {
        const problem = backend.checkCheat(code.text)
        if (problem !== "") { error.text = problem; return }
        library.addCheat(backend.gameHash, code.text, name.text)
        code.text = ""
        name.text = ""
        error.text = ""
        code.forceActiveFocus()
    }

    title: qsTr("Cheats for %1").arg(backend.gameName)
    modal: true
    onAboutToShow: { reload(); error.text = "" }
    onOpened: code.forceActiveFocus()
    Connections {
        target: dialog.library
        function onCheatsChanged(hash) { if (hash === dialog.backend.gameHash) dialog.reload() }
    }

    contentItem: ColumnLayout {
        spacing: Theme.spaceM
        RowLayout {
            Layout.fillWidth: true
            TextField {
                id: code
                objectName: "cheatCode"
                focus: true
                Layout.fillWidth: true
                placeholderText: {
                    const id = dialog.backend.systemId
                    return id === "gb" || id === "gbc" ? qsTr("00A-17B-C49  or  010138CD  or  C0A0:09")
                         : id === "snes" ? qsTr("C2B5-3D0F  or  7E0DBF09")
                         : qsTr("SXIOPO  or  0075:09")
                }
                onAccepted: dialog.add()
            }
            TextField {
                id: name
                Layout.preferredWidth: 200
                placeholderText: qsTr("Name (optional)")
                onAccepted: dialog.add()
            }
            Button { highlighted: true; text: qsTr("Add"); enabled: code.text.trim() !== ""; onClicked: dialog.add() }
        }
        Label { id: error; objectName: "cheatError"; visible: text !== ""; color: Theme.danger; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        OptionList {
            id: list
            objectName: "cheatList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: 260
            visible: dialog.cheats.length > 0
            onToggled: (id, on) => dialog.library.setCheatEnabled(id, on)
            onEmptied: code.forceActiveFocus()
            actions: [{ icon: "trash-2", hint: qsTr("Remove"), run: (id) => dialog.library.removeCheat(id) }]
        }
        Label {
            visible: dialog.cheats.length === 0
            Layout.fillHeight: true
            Layout.alignment: Qt.AlignTop
            color: Theme.textSecondary; text: qsTr("No cheats yet")
        }
    }
}
