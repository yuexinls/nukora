// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Templates as T

T.DialogButtonBox {
    id: control
    implicitWidth: contentWidth + leftPadding + rightPadding
    implicitHeight: count > 0 ? Theme.controlHeight + topPadding + bottomPadding : 0
    padding: Theme.spaceXl
    topPadding: 0
    spacing: Theme.spaceS
    alignment: Qt.AlignRight
    delegate: Button {}
    contentItem: ListView {
        implicitWidth: contentWidth
        model: control.contentModel
        spacing: control.spacing
        orientation: ListView.Horizontal
        interactive: false
    }
}
