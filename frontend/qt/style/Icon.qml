// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// One of the line icons in icons/ (Lucide), in any colour.
import QtQuick
import QtQuick.Controls.impl

IconImage {
    property string icon
    property int size: 18
    width: size
    height: size
    source: icon !== "" ? Qt.resolvedUrl("icons/" + icon + ".svg") : ""
    sourceSize: Qt.size(size, size)
    color: Theme.textSecondary
}
