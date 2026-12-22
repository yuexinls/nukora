// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// What the player presses, on a black gamepad: for viewers, and for judging a
// run (a replay shows its runner's buttons). It lights what the console sees,
// at the place of the gamepad button that does it: the player's own mapping, or
// the usual one for a run that is watched. What the console's controller does
// not have is dim. The pictures: tools/make_controllers.py.
import QtQuick
import Nukora

Item {
    id: pad

    required property Backend backend
    property int kind: 1  // 1 Xbox, 2 PlayStation
    // (The buttons, as bits of a PadButton.)
    readonly property int held: { backend.bindingsRevision; return backend.padPlaces(backend.shownButtons) }
    readonly property int has: { backend.bindingsRevision; return backend.padPlaces(backend.shownRoles) }
    readonly property string picture: "art/controllers/" + (kind === 2 ? "playstation" : "xbox")
    // The drawing's own units (the pictures' viewBox).
    readonly property rect box: kind === 2 ? Qt.rect(170, 480, 1708, 1090) : Qt.rect(285, 525, 1485, 1115)
    readonly property real s: width / box.width
    readonly property size grain: Qt.size(Math.ceil(width * Screen.devicePixelRatio), Math.ceil(width * box.height / box.width * Screen.devicePixelRatio))
    implicitWidth: 220
    implicitHeight: width * box.height / box.width

    // Each button's piece of the two pictures: [button, x, y, width, height].
    readonly property var pieces: kind === 2 ? [
        ["LeftShoulder", 400, 562, 210, 62], ["RightShoulder", 1438, 562, 210, 62],
        // (The D-pad's points reach between each other: a broad piece and a narrow one.)
        ["DpadUp", 440, 724, 108, 128], ["DpadUp", 458, 852, 72, 29], ["DpadDown", 440, 956, 108, 132], ["DpadDown", 458, 927, 72, 29],
        ["DpadLeft", 318, 852, 123, 104], ["DpadLeft", 441, 868, 33, 72], ["DpadRight", 547, 852, 127, 104], ["DpadRight", 514, 868, 33, 72],
        ["North", 1494, 717, 120, 121], ["West", 1370, 843, 123, 123], ["East", 1619, 843, 123, 123], ["South", 1494, 968, 120, 121],
        ["Back", 646, 650, 84, 146], ["Start", 1318, 650, 106, 146], ["LeftStick", 642, 1025, 226, 226], ["RightStick", 1180, 1025, 226, 226]
    ] : [
        ["LeftShoulder", 494, 530, 360, 115], ["RightShoulder", 1201, 530, 360, 115],
        ["DpadUp", 797, 999, 75, 84], ["DpadDown", 797, 1146, 75, 84], ["DpadLeft", 719, 1077, 84, 75], ["DpadRight", 866, 1077, 84, 75],
        ["", 803, 1083, 63, 63],
        ["North", 1352, 683, 113, 111], ["West", 1248, 782, 113, 111], ["East", 1456, 782, 113, 111], ["South", 1352, 885, 113, 111],
        ["Back", 881, 793, 85, 85], ["Start", 1095, 795, 85, 85], ["LeftStick", 542, 726, 223, 223], ["RightStick", 1099, 1014, 223, 223]
    ]

    Image { anchors.fill: parent; source: pad.picture + "-body.svg"; sourceSize: pad.grain }
    Repeater {
        model: pad.pieces
        delegate: Item {
            id: piece
            required property var modelData
            readonly property int bit: pad.backend.padButton(modelData[0])
            readonly property bool there: bit < 0 || ((pad.has >> bit) & 1) === 1
            readonly property bool down: bit >= 0 && ((pad.held >> bit) & 1) === 1
            objectName: "pad" + modelData[0]
            x: (modelData[1] - pad.box.x) * pad.s
            y: (modelData[2] - pad.box.y) * pad.s
            width: modelData[3] * pad.s
            height: modelData[4] * pad.s
            clip: true
            opacity: there ? 1 : 0.35
            // (At once, without a fade: a press may last a single frame.)
            Image {
                x: -piece.x
                y: -piece.y
                width: pad.width
                height: pad.implicitHeight
                source: pad.picture + (piece.down ? "-down.svg" : "-up.svg")
                sourceSize: pad.grain
            }
        }
    }
    // (Both pictures kept ready, so that the first press shows at once.)
    Image { visible: false; source: pad.picture + "-down.svg"; sourceSize: pad.grain }
}
