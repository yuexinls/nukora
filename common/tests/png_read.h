// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
// A PNG reader for tests (reference screenshots): greyscale (1/2/4/8-bit),
// grey + alpha, RGB, RGBA and palette (1/2/4/8-bit) images, not interlaced. Inflate written from
// RFC 1951 (stored, fixed and dynamic blocks); slow but plenty for 160x144.
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "common/types.h"

namespace png_read {

using emu::u32;
using emu::u8;

namespace detail {

struct Bits {
  const std::vector<u8>& d;
  size_t pos = 0;
  int bit = 0;
  bool bad = false;
  u32 get(int n) {
    u32 v = 0;
    for (int i = 0; i < n; ++i) {
      if (pos >= d.size()) {
        bad = true;
        return 0;
      }
      v |= static_cast<u32>((d[pos] >> bit) & 1) << i;
      if (++bit == 8) bit = 0, ++pos;
    }
    return v;
  }
};

struct Huff {  // canonical code from lengths
  int counts[16] = {};
  std::vector<int> symbols;
  explicit Huff(const std::vector<int>& lens) {
    for (int l : lens) ++counts[l];
    counts[0] = 0;
    int offs[16] = {};
    for (int i = 1; i < 16; ++i) offs[i] = offs[i - 1] + counts[i - 1];
    symbols.assign(lens.size(), 0);
    for (size_t s = 0; s < lens.size(); ++s)
      if (lens[s]) symbols[static_cast<size_t>(offs[lens[s]]++)] = static_cast<int>(s);
  }
  int decode(Bits& b) const {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; ++len) {
      code |= static_cast<int>(b.get(1));
      const int count = counts[len];
      if (code - count < first) return symbols[static_cast<size_t>(index + (code - first))];
      index += count;
      first = (first + count) << 1;
      code <<= 1;
    }
    return -1;
  }
};

inline bool inflate(const std::vector<u8>& z, std::vector<u8>& out) {
  if (z.size() < 6 || (z[0] & 15) != 8) return false;
  Bits b{z, 2};
  static const int lb[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
  static const int le[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const int db[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
  static const int de[] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
  for (bool last = false; !last;) {
    last = b.get(1);
    const u32 type = b.get(2);
    if (b.bad) return false;
    if (type == 0) {
      if (b.bit) b.bit = 0, ++b.pos;
      if (b.pos + 4 > z.size()) return false;
      const u32 len = z[b.pos] | (z[b.pos + 1] << 8);
      b.pos += 4;
      if (b.pos + len > z.size()) return false;
      out.insert(out.end(), z.begin() + static_cast<long>(b.pos), z.begin() + static_cast<long>(b.pos + len));
      b.pos += len;
      continue;
    }
    std::vector<int> lit_lens, dist_lens;
    if (type == 1) {
      lit_lens.assign(288, 8);
      for (int i = 144; i < 256; ++i) lit_lens[static_cast<size_t>(i)] = 9;
      for (int i = 256; i < 280; ++i) lit_lens[static_cast<size_t>(i)] = 7;
      dist_lens.assign(30, 5);
    } else if (type == 2) {
      const int hlit = static_cast<int>(b.get(5)) + 257, hdist = static_cast<int>(b.get(5)) + 1, hclen = static_cast<int>(b.get(4)) + 4;
      static const int order[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
      std::vector<int> cl_lens(19, 0);
      for (int i = 0; i < hclen; ++i) cl_lens[static_cast<size_t>(order[i])] = static_cast<int>(b.get(3));
      const Huff cl(cl_lens);
      std::vector<int> all;
      while (static_cast<int>(all.size()) < hlit + hdist) {
        const int sym = cl.decode(b);
        if (sym < 0 || b.bad) return false;
        if (sym < 16) all.push_back(sym);
        else if (sym == 16) {
          if (all.empty()) return false;
          const int r = 3 + static_cast<int>(b.get(2));
          const int v = all.back();
          all.insert(all.end(), static_cast<size_t>(r), v);
        } else if (sym == 17) all.insert(all.end(), 3 + b.get(3), 0);
        else all.insert(all.end(), 11 + b.get(7), 0);
      }
      lit_lens.assign(all.begin(), all.begin() + hlit);
      dist_lens.assign(all.begin() + hlit, all.begin() + hlit + hdist);
    } else {
      return false;
    }
    const Huff lit(lit_lens), dist(dist_lens);
    for (;;) {
      const int sym = lit.decode(b);
      if (sym < 0 || b.bad) return false;
      if (sym < 256) {
        out.push_back(static_cast<u8>(sym));
        continue;
      }
      if (sym == 256) break;
      if (sym > 285) return false;
      const int len = lb[sym - 257] + static_cast<int>(b.get(le[sym - 257]));
      const int dsym = dist.decode(b);
      if (dsym < 0 || dsym > 29) return false;
      const int d = db[dsym] + static_cast<int>(b.get(de[dsym]));
      if (d > static_cast<int>(out.size())) return false;
      for (int i = 0; i < len; ++i) out.push_back(out[out.size() - static_cast<size_t>(d)]);
    }
  }
  return true;
}

inline u32 be32(const std::vector<u8>& d, size_t at) {
  return (u32(d[at]) << 24) | (u32(d[at + 1]) << 16) | (u32(d[at + 2]) << 8) | d[at + 3];
}

}  // namespace detail

// Decodes into 0x00RRGGBB pixels (alpha dropped). False if unsupported or broken.
inline bool decode(const std::vector<u8>& png, std::vector<u32>& px, int& w, int& h) {
  using namespace detail;
  static const u8 sig[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
  if (png.size() < 8 || std::memcmp(png.data(), sig, 8) != 0) return false;
  std::vector<u8> idat;
  std::vector<u32> palette;
  int depth = 0, color = -1;
  for (size_t at = 8; at + 12 <= png.size();) {
    const u32 len = be32(png, at);
    if (at + 12 + len > png.size()) return false;
    const std::string type(png.begin() + static_cast<long>(at + 4), png.begin() + static_cast<long>(at + 8));
    const size_t data = at + 8;
    if (type == "IHDR") {
      w = static_cast<int>(be32(png, data));
      h = static_cast<int>(be32(png, data + 4));
      depth = png[data + 8];
      color = png[data + 9];
      if (png[data + 12] != 0) return false;  // interlaced
    } else if (type == "PLTE") {
      for (u32 i = 0; i + 2 < len; i += 3)
        palette.push_back(u32(png[data + i]) << 16 | u32(png[data + i + 1]) << 8 | png[data + i + 2]);
    } else if (type == "IDAT") {
      idat.insert(idat.end(), png.begin() + static_cast<long>(data), png.begin() + static_cast<long>(data + len));
    }
    at += 12 + len;
  }
  int channels;
  switch (color) {
    case 0: channels = 1; break;
    case 2: channels = 3; break;
    case 3: channels = 1; break;
    case 4: channels = 2; break;
    case 6: channels = 4; break;
    default: return false;
  }
  if (w <= 0 || h <= 0) return false;
  if (depth != 8 && !((color == 0 || color == 3) && (depth == 1 || depth == 2 || depth == 4))) return false;
  std::vector<u8> raw;
  if (!inflate(idat, raw)) return false;
  const size_t bits = static_cast<size_t>(channels * depth);
  const size_t bpp = bits >= 8 ? bits / 8 : 1;  // (the filters' byte distance)
  const size_t stride = (static_cast<size_t>(w) * bits + 7) / 8;
  if (raw.size() < (stride + 1) * static_cast<size_t>(h)) return false;
  std::vector<u8> prev(stride, 0), cur(stride);
  px.clear();
  for (int y = 0; y < h; ++y) {
    const u8* row = &raw[static_cast<size_t>(y) * (stride + 1)];
    for (size_t i = 0; i < stride; ++i) {
      const int a = i >= bpp ? cur[i - bpp] : 0, b = prev[i], c = i >= bpp ? prev[i - bpp] : 0;
      int pred = 0;
      switch (row[0]) {
        case 0: break;
        case 1: pred = a; break;
        case 2: pred = b; break;
        case 3: pred = (a + b) / 2; break;
        case 4: {
          const int p = a + b - c, pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c);
          pred = pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
          break;
        }
        default: return false;
      }
      cur[i] = static_cast<u8>(row[1 + i] + pred);
    }
    for (int x = 0; x < w; ++x) {
      if (depth < 8) {
        const size_t bit = static_cast<size_t>(x) * static_cast<size_t>(depth);
        const u32 sample = (cur[bit / 8] >> (8 - depth - static_cast<int>(bit % 8))) & ((1u << depth) - 1);
        if (color == 0) px.push_back((sample * 255 / ((1u << depth) - 1)) * 0x010101);
        else px.push_back(sample < palette.size() ? palette[sample] : 0);
        continue;
      }
      const u8* p = &cur[static_cast<size_t>(x) * bpp];
      u32 v;
      if (color == 0 || color == 4) v = u32(p[0]) * 0x010101;
      else if (color == 3) v = p[0] < palette.size() ? palette[p[0]] : 0;
      else v = u32(p[0]) << 16 | u32(p[1]) << 8 | p[2];
      px.push_back(v);
    }
    prev = cur;
  }
  return true;
}

inline bool load(const std::string& path, std::vector<u32>& px, int& w, int& h) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  const std::vector<u8> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  return decode(data, px, w, h);
}

}  // namespace png_read
