// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "frontend/image_scale.h"

#include <algorithm>
#include <cmath>

namespace emu::frontend {

namespace {

// Source index under target pixel `d`'s centre: floor((d + 0.5) * src / dst).
int nearest(int d, int src, int dst) {
  const long long s = (2LL * d + 1) * src / (2LL * dst);
  return static_cast<int>(std::min<long long>(s, src - 1));
}

struct Tap {  // the two source pixels around a target pixel's centre, and the weight of the second
  int a, b;
  float t;
};

std::vector<Tap> taps(int src, int dst) {
  std::vector<Tap> out(static_cast<size_t>(dst));
  for (int d = 0; d < dst; ++d) {
    const double u = (d + 0.5) * src / dst - 0.5;
    const double f = std::floor(u);
    const int a = static_cast<int>(f);
    out[static_cast<size_t>(d)] = {std::clamp(a, 0, src - 1), std::clamp(a + 1, 0, src - 1), static_cast<float>(u - f)};
  }
  return out;
}

}  // namespace

std::vector<u32> scale_image(const u32* src, int src_w, int src_h, int dst_w, int dst_h, bool smooth) {
  if (!src || src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0) return {};
  std::vector<u32> out(static_cast<size_t>(dst_w) * static_cast<size_t>(dst_h));
  if (!smooth) {
    std::vector<int> xs(static_cast<size_t>(dst_w));
    for (int x = 0; x < dst_w; ++x) xs[static_cast<size_t>(x)] = nearest(x, src_w, dst_w);
    for (int y = 0; y < dst_h; ++y) {
      const u32* row = src + static_cast<size_t>(nearest(y, src_h, dst_h)) * static_cast<size_t>(src_w);
      u32* dst = out.data() + static_cast<size_t>(y) * static_cast<size_t>(dst_w);
      for (int x = 0; x < dst_w; ++x) dst[x] = row[xs[static_cast<size_t>(x)]];
    }
    return out;
  }
  const std::vector<Tap> tx = taps(src_w, dst_w), ty = taps(src_h, dst_h);
  auto channel = [](u32 p, int shift) { return static_cast<float>((p >> shift) & 0xff); };
  for (int y = 0; y < dst_h; ++y) {
    const Tap& v = ty[static_cast<size_t>(y)];
    const u32* r0 = src + static_cast<size_t>(v.a) * static_cast<size_t>(src_w);
    const u32* r1 = src + static_cast<size_t>(v.b) * static_cast<size_t>(src_w);
    u32* dst = out.data() + static_cast<size_t>(y) * static_cast<size_t>(dst_w);
    for (int x = 0; x < dst_w; ++x) {
      const Tap& h = tx[static_cast<size_t>(x)];
      const u32 p00 = r0[h.a], p01 = r0[h.b], p10 = r1[h.a], p11 = r1[h.b];
      u32 pixel = 0;
      for (int shift = 0; shift <= 16; shift += 8) {
        const float top = channel(p00, shift) + (channel(p01, shift) - channel(p00, shift)) * h.t;
        const float bottom = channel(p10, shift) + (channel(p11, shift) - channel(p10, shift)) * h.t;
        const float c = top + (bottom - top) * v.t;
        pixel |= static_cast<u32>(std::clamp(static_cast<int>(c + 0.5f), 0, 255)) << shift;
      }
      dst[x] = pixel;
    }
  }
  return out;
}

}  // namespace emu::frontend
