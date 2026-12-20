// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <vector>

#include "common/types.h"

namespace emu::frontend {

// Resizes a picture (0x00RRGGBB, rows back to back) to dst_w x dst_h the way
// the screen's texture sampling does, so a screenshot matches what was shown:
// nearest-neighbour (sharp pixels) samples the source pixel under each target
// pixel's centre; `smooth` is bilinear between the four nearest source pixel
// centres, edges clamped (Qt's Linear filtering). Empty if a size is not positive.
std::vector<u32> scale_image(const u32* src, int src_w, int src_h, int dst_w, int dst_h, bool smooth);

}  // namespace emu::frontend
