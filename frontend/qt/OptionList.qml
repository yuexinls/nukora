// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// A list of things that can be on or off, each with a few actions at its right
// (a game's cheats, its mods). Show it with show(): the keyboard's or gamepad's
// place in the list survives the change (the row, or the thing that moved).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import NukoraStyle

ListView {
    id: list

    // [{ icon, hint, enabled(row) (optional), run(id) }]
    property var actions: []
    signal toggled(var id, bool on)
    signal emptied()  // the last one is gone, and the focus was here

    // options: [{ id, text, enabled }]
    function show(options) {
        const held = activeFocus, id = focusId, column = focusColumn
        let row = Math.max(0, model ? model.findIndex(o => o.id === id) : 0)
        model = options
        if (!held) return
        if (options.length === 0) { emptied(); return }
        const same = options.findIndex(o => o.id === id)
        row = same >= 0 ? same : Math.min(row, options.length - 1)
        positionViewAtIndex(row, ListView.Contain)
        forceLayout()
        const item = itemAtIndex(row)
        if (item) item.focusOn(column)
    }
    property var focusId
    property int focusColumn: -1  // -1: the checkbox, else an action

    clip: true
    spacing: 4
    model: []
    boundsBehavior: Flickable.StopAtBounds
    keyNavigationEnabled: false
    ScrollBar.vertical: ScrollBar {}

    delegate: Rectangle {
        id: entry
        required property var modelData
        required property int index
        function focusOn(column) {
            const wanted = column >= 0 ? buttons.itemAt(column) : box
            ;(wanted && wanted.enabled ? wanted : box).forceActiveFocus(Qt.TabFocusReason)
        }
        function focused(column) {
            list.focusId = modelData.id
            list.focusColumn = column
            list.positionViewAtIndex(index, ListView.Contain)
        }
        width: ListView.view.width
        height: 48
        radius: Theme.radiusButton
        color: Theme.background
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.spaceM
            anchors.rightMargin: Theme.spaceS
            spacing: Theme.spaceXs
            CheckBox {
                id: box
                objectName: "optionBox"
                Layout.fillWidth: true
                text: entry.modelData.text
                checked: entry.modelData.enabled
                onToggled: list.toggled(entry.modelData.id, checked)
                onActiveFocusChanged: if (activeFocus) entry.focused(-1)
            }
            Repeater {
                id: buttons
                model: list.actions
                delegate: ToolButton {
                    required property var modelData
                    required property int index
                    icon.name: modelData.icon
                    enabled: !modelData.enabled || modelData.enabled(entry.index)
                    onClicked: modelData.run(entry.modelData.id)
                    onActiveFocusChanged: if (activeFocus) entry.focused(index)
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: modelData.hint
                }
            }
        }
    }
}
