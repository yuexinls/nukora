// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

namespace emu::frontend {

// Nukora's look for the interface: the control style in style/ and its fonts.
// After the QGuiApplication, before the first QML is loaded; the program also
// needs Q_IMPORT_QML_PLUGIN(NukoraStylePlugin).
void set_up_ui();

}  // namespace emu::frontend
