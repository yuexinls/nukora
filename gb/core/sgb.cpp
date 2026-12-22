// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.
#include "gb/core/sgb.h"

#include <algorithm>

namespace emu::gb {

namespace {

enum Command : u8 {
  Pal01 = 0x00, Pal23 = 0x01, Pal03 = 0x02, Pal12 = 0x03,
  AttrBlk = 0x04, AttrLin = 0x05, AttrDiv = 0x06, AttrChr = 0x07,
  PalSet = 0x0A, PalTrn = 0x0B, MltReq = 0x11, ChrTrn = 0x13, PctTrn = 0x14, AttrTrn = 0x15, AttrSet = 0x16, MaskEn = 0x17,
};

// A _TRN command's picture is read this many finished frames after it: the
// Super Game Boy takes 5 (Pan Docs), in pieces, from the next frame's start;
// the third is whole and shown well before a game takes its data away.
constexpr u8 kTransferFrames = 3;
constexpr u8 kFadeFrames = 32;  // the old border out, and as long for the new one in

// The Super Game Boy's palette 1-A, shown until a game sends its own.
constexpr u16 kFirstPalette[4] = {0x67BF, 0x265B, 0x10B5, 0x2866};

u32 rgb(u16 c, int level = kFadeFrames) {  // level: how much of a fade is done
  auto channel = [&](int shift) {
    const u32 v = u32(c >> shift) & 31;
    return (v << 3 | v >> 2) * u32(level) / kFadeFrames;
  };
  return channel(0) << 16 | channel(5) << 8 | channel(10);
}

}  // namespace

void Sgb::reset(bool speaks) {
  *this = Sgb{};
  speaks_ = speaks;
  for (auto& p : palettes_) std::copy(std::begin(kFirstPalette), std::end(kFirstPalette), p.begin());
}

// ---- packets -----------------------------------------------------------------
// Both lines low: a packet begins. Then each bit is one line low (P14: 0,
// P15: 1), with both high before it. After 128 bits, a 0 ends the packet.

void Sgb::write(u8 value) {
  value &= 0x30;
  const u8 before = lines_;
  lines_ = value;
  // P15 going high: the next player's controller.
  if ((value & 0x20) && !(before & 0x20)) player_ = u8((player_ + 1) & player_mask_);
  if (!speaks_ || value == before) return;
  switch (value) {
    case 0x00:
      receiving_ = true;
      ready_ = false;
      bits_ = 0;
      break;
    case 0x30: ready_ = true; break;
    default: {
      if (!receiving_ || !ready_) break;
      ready_ = false;
      const bool one = value == 0x10;
      if (bits_ == 128) {  // the stop bit
        receiving_ = false;
        if (one) {  // (not one: the packet is lost, and the command with it)
          packet_ = 0;
          break;
        }
        if (packet_ == 0) packets_ = u8(std::max(1, data_[0] & 7));
        if (++packet_ >= packets_) {
          packet_ = 0;
          command();
          data_.fill(0);
        }
        break;
      }
      const size_t at = size_t(packet_) * 16 + bits_ / 8;
      const u8 bit = u8(1 << (bits_ & 7));
      data_[at] = u8(one ? data_[at] | bit : data_[at] & ~bit);
      ++bits_;
    }
  }
}

void Sgb::command() {
  const u8 code = data_[0] >> 3, arg = data_[1];
  switch (code) {
    case Pal01: set_palettes(0, 1); break;
    case Pal23: set_palettes(2, 3); break;
    case Pal03: set_palettes(0, 3); break;
    case Pal12: set_palettes(1, 2); break;
    case AttrBlk: attr_blk(); break;
    case AttrLin: attr_lin(); break;
    case AttrDiv: attr_div(); break;
    case AttrChr: attr_chr(); break;
    case PalSet: {
      for (int p = 0; p < 4; ++p) {
        const size_t from = size_t(word(1 + p * 2) & 0x1FF) * 4;
        for (size_t i = 0; i < 4; ++i) palettes_[size_t(p)][i] = system_palettes_[from + i];
      }
      if (data_[9] & 0x80) use_attr_file(data_[9] & 0x3F);
      if (data_[9] & 0x40) mask_ = 0;
      break;
    }
    case AttrSet:
      use_attr_file(arg & 0x3F);
      if (arg & 0x40) mask_ = 0;
      break;
    case MltReq: {
      const u8 now = player_mask_ == 0 ? 0 : arg & 3 ? player_ : 0;
      player_mask_ = arg & 3;
      player_ = u8((player_mask_ == 2 && now ? now + 1 : now) & player_mask_);
      break;
    }
    case MaskEn: mask_ = arg & 3; break;
    case PalTrn: case ChrTrn: case PctTrn: case AttrTrn:
      transfer_ = code;
      transfer_arg_ = arg;
      transfer_frames_ = kTransferFrames;
      break;
    default: break;  // (what only the cartridge's own program does)
  }
}

// ---- colours -------------------------------------------------------------------

// Colour 0 is one for all four palettes, wherever it is set.
void Sgb::set_palettes(int a, int b) {
  const u16 shared = u16(word(1) & 0x7FFF);
  for (auto& p : palettes_) p[0] = shared;
  for (int i = 0; i < 3; ++i) {
    palettes_[size_t(a)][size_t(i + 1)] = u16(word(3 + i * 2) & 0x7FFF);
    palettes_[size_t(b)][size_t(i + 1)] = u16(word(9 + i * 2) & 0x7FFF);
  }
}

void Sgb::attr_blk() {
  const int sets = std::min<int>(data_[1], 18);
  for (int s = 0; s < sets; ++s) {
    const u8* d = &data_[size_t(2 + s * 6)];
    const bool inside = d[0] & 1, outside = d[0] & 4;
    bool line = d[0] & 2;
    int line_palette = (d[1] >> 2) & 3;
    // Only the inside, or only the outside: the line goes with it.
    if (!line && inside != outside) line = true, line_palette = inside ? d[1] & 3 : (d[1] >> 4) & 3;
    const int x1 = d[2] & 31, y1 = d[3] & 31, x2 = d[4] & 31, y2 = d[5] & 31;
    for (int y = 0; y < 18; ++y)
      for (int x = 0; x < 20; ++x) {
        if (x < x1 || x > x2 || y < y1 || y > y2) {
          if (outside) set_attr(x, y, d[1] >> 4);
        } else if (x > x1 && x < x2 && y > y1 && y < y2) {
          if (inside) set_attr(x, y, d[1]);
        } else if (line) {
          set_attr(x, y, line_palette);
        }
      }
  }
}

void Sgb::attr_lin() {
  const int sets = std::min<int>(data_[1], int(data_.size()) - 2);
  for (int s = 0; s < sets; ++s) {
    const u8 d = data_[size_t(2 + s)];
    const int at = d & 31, palette = d >> 5;
    if (d & 0x80) for (int x = 0; x < 20; ++x) set_attr(x, at, palette);
    else for (int y = 0; y < 18; ++y) set_attr(at, y, palette);
  }
}

void Sgb::attr_div() {
  const u8 d = data_[1];
  const int at = data_[2] & 31;
  for (int y = 0; y < 18; ++y)
    for (int x = 0; x < 20; ++x) {
      const int v = d & 0x40 ? y : x;
      set_attr(x, y, v < at ? d >> 2 : v == at ? d >> 4 : d);
    }
}

void Sgb::attr_chr() {
  int x = data_[1] & 31, y = data_[2] & 31;
  const int sets = std::min(std::min<int>(word(3), 360), (int(data_.size()) - 6) * 4);
  const bool down = data_[5] & 1;
  for (int s = 0; s < sets; ++s) {
    set_attr(x, y, data_[size_t(6 + s / 4)] >> (6 - 2 * (s & 3)));
    if (down) {
      if (++y >= 18) y = 0, x = x >= 19 ? 0 : x + 1;
    } else if (++x >= 20) {
      x = 0, y = y >= 17 ? 0 : y + 1;
    }
  }
}

void Sgb::use_attr_file(int file) {
  if (file >= 45) return;
  const u8* f = &attr_files_[size_t(file) * 90];
  for (size_t i = 0; i < attr_.size(); ++i) attr_[i] = (f[i / 4] >> (6 - 2 * (i & 3))) & 3;
}

// ---- the screen ------------------------------------------------------------------

void Sgb::frame(const u16* shades, bool lcd_on) {
  if (transfer_ && lcd_on && --transfer_frames_ == 0) {
    // The picture's first 256 tiles, 20 a row, back into their 16 bytes each.
    for (int t = 0; t < 256; ++t)
      for (int row = 0; row < 8; ++row) {
        const u16* px = shades + (t / 20 * 8 + row) * 160 + (t % 20) * 8;
        u8 low = 0, high = 0;
        for (int i = 0; i < 8; ++i) low = u8(low << 1 | (px[i] & 1)), high = u8(high << 1 | (px[i] >> 1 & 1));
        picture_data_[size_t(t * 16 + row * 2)] = low;
        picture_data_[size_t(t * 16 + row * 2 + 1)] = high;
      }
    transfer();
    transfer_ = 0;
  }
  if (mask_ != 1)
    for (size_t i = 0; i < screen_.size(); ++i) screen_[i] = u8(shades[i] & 3);
  // A new border: the old one fades out, then the new one in.
  if (border_next_ && ++fade_ == kFadeFrames) {
    tiles_ = next_tiles_;
    map_ = next_map_;
    border_palettes_ = next_palettes_;
    border_ready_ = true;
  }
  if (fade_ == 2 * kFadeFrames) border_next_ = false, fade_ = 0;
}

void Sgb::transfer() {
  auto at = [&](size_t i) { return u16(picture_data_[i] | picture_data_[i + 1] << 8); };
  switch (transfer_) {
    case PalTrn:
      for (size_t i = 0; i < system_palettes_.size(); ++i) system_palettes_[i] = at(i * 2) & 0x7FFF;
      break;
    case AttrTrn: std::copy_n(picture_data_.begin(), attr_files_.size(), attr_files_.begin()); break;
    case ChrTrn: std::copy(picture_data_.begin(), picture_data_.end(), next_tiles_.begin() + (transfer_arg_ & 1 ? 0x1000 : 0)); break;
    case PctTrn:
      for (size_t i = 0; i < next_map_.size(); ++i) next_map_[i] = at(i * 2);
      for (size_t i = 0; i < next_palettes_.size(); ++i) next_palettes_[i] = at(0x800 + i * 2) & 0x7FFF;
      // (During a change: the way out goes on, or starts again from the light the new one had.)
      if (fade_ > kFadeFrames) fade_ = u8(2 * kFadeFrames - fade_);
      if (!border_ready_ && !border_next_) fade_ = kFadeFrames - 1;  // (nothing to fade out)
      border_next_ = true;
      break;
    default: break;
  }
}

void Sgb::compose(u32* out) const {
  // The backdrop behind the border's colour 0 is the shared colour 0.
  const int level = !border_next_ ? kFadeFrames : fade_ < kFadeFrames ? kFadeFrames - fade_ : fade_ - kFadeFrames;
  if (border_ready_) {
    std::array<u32, 64> colors;
    for (size_t i = 0; i < 64; ++i) colors[i] = rgb(i & 15 ? border_palettes_[i] : palettes_[0][0], level);
    for (int y = 0; y < kHeight; ++y)
      for (int cell = 0; cell < 32; ++cell) {
        const u16 e = map_[size_t(y / 8 * 32 + cell)];
        const int row = e & 0x8000 ? 7 - (y & 7) : y & 7;
        const u8* t = &tiles_[size_t(e & 0xFF) * 32 + size_t(row) * 2];
        const size_t palette = size_t(e >> 10 & 3) * 16;
        for (int i = 0; i < 8; ++i) {
          const int bit = e & 0x4000 ? i : 7 - i;
          const size_t c = size_t((t[0] >> bit & 1) | (t[1] >> bit & 1) << 1 | (t[16] >> bit & 1) << 2 | (t[17] >> bit & 1) << 3);
          out[y * kWidth + cell * 8 + i] = c ? colors[palette + c] : 0xFF000000 | colors[0];  // (marked: see-through)
        }
      }
  } else {
    std::fill_n(out, kWidth * kHeight, 0u);
  }
  u32 colors[4][4];
  for (int p = 0; p < 4; ++p)
    for (int i = 0; i < 4; ++i) colors[p][i] = rgb(palette_color(p, i));
  for (int y = 0; y < 144; ++y) {
    u32* line = out + (kScreenY + y) * kWidth + kScreenX;
    for (int x = 0; x < 160; ++x) {
      if (border_ready_ && !(line[x] & 0xFF000000)) continue;  // (the border may cover the screen)
      line[x] = mask_ == 2 ? 0 : mask_ == 3 ? colors[0][0] : colors[attr_[size_t(y / 8 * 20 + x / 8)]][screen_[size_t(y * 160 + x)]];
    }
  }
  for (int i = 0; i < kWidth * kHeight; ++i) out[i] &= 0xFFFFFF;
}

void Sgb::serialize(Archive& ar) {
  ar.io(data_);
  ar.io(bits_);
  ar.io(packet_);
  ar.io(packets_);
  ar.io(lines_);
  ar.io(speaks_);
  ar.io(receiving_);
  ar.io(ready_);
  ar.io(player_mask_);
  ar.io(player_);
  ar.io(mask_);
  for (auto& p : palettes_) ar.io(p);
  ar.io(attr_);
  ar.io(system_palettes_);
  ar.io(attr_files_);
  ar.io(screen_);
  ar.io(transfer_);
  ar.io(transfer_arg_);
  ar.io(transfer_frames_);
  ar.io(tiles_);
  ar.io(next_tiles_);
  ar.io(map_);
  ar.io(next_map_);
  ar.io(border_palettes_);
  ar.io(next_palettes_);
  ar.io(border_ready_);
  ar.io(border_next_);
  ar.io(fade_);
  ar.require(bits_ <= 128 && packet_ < 7 && packets_ <= 7 && player_mask_ < 4 &&
             player_ < 4 && mask_ < 4 && fade_ < 2 * 32 && (!transfer_ || transfer_frames_ > 0));
  // (values from a damaged file must not index outside a table)
  for (u8& a : attr_) a &= 3;
  for (u8& s : screen_) s &= 3;
}

}  // namespace emu::gb
