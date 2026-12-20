// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// scale_image: sharp resizing copies whole pixels the way nearest-neighbour
// texture sampling does; smooth resizing blends like linear sampling.
#include <vector>

#include "common/tests/test_util.h"
#include "frontend/image_scale.h"

using namespace emu;
using emu::frontend::scale_image;

int main() {
  const std::vector<u32> two_by_two = {0x000000, 0xffffff,   // black white
                                       0xff0000, 0x0000ff};  // red   blue
  {  // whole-number scale: each pixel becomes a 3x3 block
    const auto out = scale_image(two_by_two.data(), 2, 2, 6, 6, false);
    CHECK(out.size() == 36u);
    for (int y = 0; y < 6; ++y)
      for (int x = 0; x < 6; ++x) CHECK(out[static_cast<size_t>(y * 6 + x)] == two_by_two[static_cast<size_t>((y / 3) * 2 + x / 3)]);
  }
  {  // uneven scale (the TV shape's 8:7): only source colours, in order, nothing lost
    std::vector<u32> row(7);
    for (int i = 0; i < 7; ++i) row[static_cast<size_t>(i)] = static_cast<u32>(i);
    const auto out = scale_image(row.data(), 7, 1, 8, 1, false);
    CHECK(out.size() == 8u);
    CHECK(out.front() == 0 && out.back() == 6);
    for (size_t i = 1; i < out.size(); ++i) CHECK(out[i] == out[i - 1] || out[i] == out[i - 1] + 1);
  }
  {  // same size: unchanged, sharp or smooth
    CHECK(scale_image(two_by_two.data(), 2, 2, 2, 2, false) == two_by_two);
    CHECK(scale_image(two_by_two.data(), 2, 2, 2, 2, true) == two_by_two);
  }
  {  // smooth: corners keep their colour (edges clamp), the middle is the average
    const auto out = scale_image(two_by_two.data(), 2, 2, 4, 4, true);
    CHECK(out[0] == 0x000000);
    CHECK(out[3] == 0xffffff);
    CHECK(out[12] == 0xff0000);
    CHECK(out[15] == 0x0000ff);
    // Pixel (1,1) sits a quarter of the way from black towards the others: 9/16 black,
    // 3/16 white, 3/16 red, 1/16 blue.
    const u32 p = out[5];
    CHECK_EQ((p >> 16) & 0xff, 96);  // red:   (3 + 3) / 16 of 255 = 95.6
    CHECK_EQ((p >> 8) & 0xff, 48);   // green: 3 / 16 of 255 = 47.8
    CHECK_EQ(p & 0xff, 64);          // blue:  (3 + 1) / 16 of 255 = 63.75
  }
  CHECK(scale_image(two_by_two.data(), 2, 2, 0, 4, false).empty());
  CHECK(scale_image(nullptr, 2, 2, 4, 4, false).empty());
  return test_exit_code("image_scale_test");
}
