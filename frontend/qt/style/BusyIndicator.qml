// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

import QtQuick
import QtQuick.Templates as T

T.BusyIndicator {
    id: control
    implicitWidth: 22
    implicitHeight: 22
    contentItem: Icon {
        icon: "refresh-cw"
        visible: control.running
        color: Theme.brand
        RotationAnimation on rotation {
            running: control.running && control.visible
            from: 0; to: 360
            duration: 1200
            loops: Animation.Infinite
        }
    }
}
