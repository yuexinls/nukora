// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.
// The Super Game Boy's side of the joypad port (gb/core/sgb.h), fed with
// packets as a game sends them: palettes, attributes, transfers through the
// screen, the border and its change, masks, players; then nonsense.
#include <vector>

#include "common/archive.h"
#include "common/tests/test_util.h"
#include "gb/core/sgb.h"

using namespace emu;
using gb::Sgb;

namespace {

void send(Sgb& s, std::vector<u8> bytes) {
  bytes.resize((bytes.size() + 15) / 16 * 16);
  for (size_t p = 0; p < bytes.size(); p += 16) {
    s.write(0x00);
    s.write(0x30);
    for (size_t i = 0; i < 128; ++i) {
      s.write(bytes[p + i / 8] >> (i & 7) & 1 ? 0x10 : 0x20);
      s.write(0x30);
    }
    s.write(0x20);
    s.write(0x30);
  }
}

// 4 KiB as the screen would show it (tiles 0-255, 20 a row).
std::vector<u16> as_screen(const std::vector<u8>& data) {
  std::vector<u16> px(160 * 144);
  for (size_t t = 0; t < 256; ++t)
    for (size_t row = 0; row < 8; ++row)
      for (size_t i = 0; i < 8; ++i)
        px[(t / 20 * 8 + row) * 160 + t % 20 * 8 + i] =
            u16((data[t * 16 + row * 2] >> (7 - i) & 1) | (data[t * 16 + row * 2 + 1] >> (7 - i) & 1) << 1);
  return px;
}

void frames(Sgb& s, const std::vector<u16>& px, int n) {
  for (int i = 0; i < n; ++i) s.frame(px.data(), true);
}

void transfer(Sgb& s, std::vector<u8> command, std::vector<u8> data) {
  data.resize(0x1000);
  send(s, std::move(command));
  frames(s, as_screen(data), 5);
}

void put(std::vector<u8>& v, size_t at, u16 value) { v[at] = u8(value), v[at + 1] = u8(value >> 8); }

const std::vector<u16> kBlank(160 * 144, 0), kDark(160 * 144, 3);

void palettes_and_attributes() {
  Sgb s;
  s.reset(true);
  // PAL01: colour 0 is everyone's.
  send(s, {0x01, 0xFF, 0x7F, 1, 0, 2, 0, 3, 0, 4, 0, 5, 0, 6, 0});
  CHECK(s.palette_color(0, 1) == 1 && s.palette_color(0, 3) == 3 && s.palette_color(1, 1) == 4 && s.palette_color(1, 3) == 6);
  CHECK(s.palette_color(2, 0) == 0x7FFF && s.palette_color(3, 0) == 0x7FFF);
  // ATTR_BLK: inside 1, line 2, outside 3.
  send(s, {0x21, 1, 7, 1 | 2 << 2 | 3 << 4, 5, 4, 10, 9});
  CHECK(s.attribute(6, 5) == 1 && s.attribute(5, 4) == 2 && s.attribute(10, 9) == 2 && s.attribute(4, 4) == 3 && s.attribute(19, 17) == 3);
  // Only the inside: the line goes with it; the outside stays.
  send(s, {0x21, 1, 1, 2, 5, 4, 10, 9});
  CHECK(s.attribute(6, 5) == 2 && s.attribute(5, 4) == 2 && s.attribute(4, 4) == 3);
  // ... and only the outside.
  send(s, {0x21, 1, 4, 1 << 4, 5, 4, 10, 9});
  CHECK(s.attribute(5, 4) == 1 && s.attribute(0, 0) == 1 && s.attribute(6, 5) == 2);
  // ATTR_LIN: a column, then a row over it.
  send(s, {0x29, 2, 7 | 3 << 5, 0x80 | 2 | 0 << 5});
  CHECK(s.attribute(7, 0) == 3 && s.attribute(7, 17) == 3 && s.attribute(7, 2) == 0 && s.attribute(0, 2) == 0);
  // ATTR_DIV: above 1, on the line 2, below 3.
  send(s, {0x31, 0x40 | 3 | 1 << 2 | 2 << 4, 8});
  CHECK(s.attribute(0, 7) == 1 && s.attribute(19, 8) == 2 && s.attribute(3, 9) == 3);
  // ATTR_CHR: five cells from (18, 0), left to right, onto the next line; and downwards.
  send(s, {0x39, 18, 0, 5, 0, 0, 1 << 6 | 2 << 4 | 3 << 2 | 0, 2 << 6});
  CHECK(s.attribute(18, 0) == 1 && s.attribute(19, 0) == 2 && s.attribute(0, 1) == 3 && s.attribute(1, 1) == 0 && s.attribute(2, 1) == 2);
  send(s, {0x39, 4, 17, 2, 0, 1, 2 << 6 | 1 << 4});
  CHECK(s.attribute(4, 17) == 2 && s.attribute(5, 0) == 1);
  // A command of two packets: 5 blocks of 6 bytes.
  std::vector<u8> two = {4 << 3 | 2, 4};
  for (int i = 0; i < 4; ++i) two.insert(two.end(), {3, u8(i | i << 2), u8(i), u8(i), u8(i), u8(i)});
  send(s, two);
  for (int i = 0; i < 4; ++i) CHECK(s.attribute(i, i) == i);
}

void transfers() {
  Sgb s;
  s.reset(true);
  // PAL_TRN and ATTR_TRN, then PAL_SET with both.
  std::vector<u8> pal(0x1000), files(0x1000);
  for (u16 i = 0; i < 2048; ++i) put(pal, size_t(i) * 2, u16(i & 0x7FFF));
  for (size_t i = 0; i < 90; ++i) files[3 * 90 + i] = 0x1B;  // cells 0, 1, 2, 3...
  transfer(s, {0x0B << 3 | 1}, pal);
  transfer(s, {0x15 << 3 | 1}, files);
  send(s, {0x17 << 3 | 1, 2});  // (black meanwhile)
  CHECK(s.mask() == 2);
  send(s, {0x0A << 3 | 1, 10, 0, 20, 0, 0xFF, 1, 5, 0, 0x80 | 0x40 | 3});
  CHECK(s.palette_color(0, 0) == 40 && s.palette_color(1, 1) == 81 && s.palette_color(2, 3) == 511 * 4 + 3);
  CHECK(s.attribute(0, 0) == 0 && s.attribute(1, 0) == 1 && s.attribute(3, 17) == 3 && s.mask() == 0);
  // A border: tile 1 colour 5 everywhere but the middle, mirrored tile 2 in a corner; faded in.
  std::vector<u32> out(size_t(Sgb::kWidth) * Sgb::kHeight);
  std::vector<u8> tiles(0x1000), map(0x1000);
  for (size_t r = 0; r < 8; ++r) tiles[32 + r * 2] = 0xFF, tiles[32 + 16 + r * 2] = 0xFF;  // 1 + 4
  tiles[64] = 0x80;                                                                       // one pixel, top left
  for (size_t y = 0; y < 28; ++y)
    for (size_t x = 0; x < 32; ++x) {
      const bool middle = x >= 6 && x < 26 && y >= 5 && y < 23;
      put(map, (y * 32 + x) * 2, middle ? 0x1000 : 0x1401);
    }
  put(map, 0, u16(0xC000 | 0x1000 | 2));  // both ways: the pixel at the tile's bottom right
  put(map, 0x800 + 1 * 2, 0x001F);
  put(map, 0x820 + 5 * 2, 0x7C00);
  transfer(s, {0x13 << 3 | 1, 0}, tiles);
  CHECK(!s.has_border());
  transfer(s, {0x14 << 3 | 1}, map);
  frames(s, kDark, 80);
  CHECK(s.has_border());
  s.compose(out.data());
  CHECK(out[7 * 256 + 7] == 0xFF0000 && out[0] == out[6 * 256 + 6] && out[256 * 224 - 1] == 0x0000FF);
  // (its backdrop is colour 0; the middle is the Game Boy's screen, through its attributes)
  const u32 shade3 = out[size_t(Sgb::kScreenY) * 256 + Sgb::kScreenX];
  CHECK(shade3 == 0x5A0800u);
  // Masks: frozen keeps the picture, black, colour 0.
  send(s, {0x17 << 3 | 1, 1});
  frames(s, kBlank, 2);
  s.compose(out.data());
  CHECK(out[size_t(Sgb::kScreenY) * 256 + Sgb::kScreenX] == shade3);
  send(s, {0x17 << 3 | 1, 2});
  s.compose(out.data());
  CHECK(out[size_t(Sgb::kScreenY) * 256 + Sgb::kScreenX] == 0);
  send(s, {0x17 << 3 | 1, 3});
  s.compose(out.data());
  CHECK(out[size_t(Sgb::kScreenY) * 256 + Sgb::kScreenX] == out[0]);
  // With the screen off, a transfer waits.
  send(s, {0x0B << 3 | 1});
  for (int i = 0; i < 10; ++i) s.frame(kBlank.data(), false);
  send(s, {0x0A << 3 | 1, 10, 0, 10, 0, 10, 0, 10, 0});
  CHECK(s.palette_color(0, 1) == 41);
  frames(s, kDark, 3);
  send(s, {0x0A << 3 | 1, 10, 0, 10, 0, 10, 0, 10, 0});
  CHECK(s.palette_color(0, 1) == 0x7FFF);

  // The whole of it in a state.
  std::vector<u8> state;
  {
    Archive ar(state, Archive::Mode::Save);
    s.serialize(ar);
  }
  Sgb t;
  t.reset(false);
  Archive in(state, Archive::Mode::Load);
  t.serialize(in);
  CHECK(in.ok() && in.remaining() == 0);
  std::vector<u32> again(out.size());
  s.compose(out.data());
  t.compose(again.data());
  CHECK(out == again && t.has_border());
}

void players_and_silence() {
  Sgb s;
  s.reset(true);
  auto next = [&] {
    s.write(0x10);
    s.write(0x30);
  };
  next();
  CHECK(s.id_lines() == 0x0F && s.players() == 1);
  send(s, {0x11 << 3 | 1, 3});
  CHECK(s.players() == 4 && s.id_lines() == 0x0F);
  next();
  CHECK(s.id_lines() == 0x0E && s.player() == 1);
  next(), next();
  CHECK(s.id_lines() == 0x0C);
  next();
  CHECK(s.id_lines() == 0x0F);
  send(s, {0x11 << 3 | 1, 0});
  CHECK(s.players() == 1 && s.id_lines() == 0x0F);
  // A cartridge not made for it: nothing it does on the port counts.
  s.reset(false);
  send(s, {0x11 << 3 | 1, 1});
  send(s, {0x01, 1, 0, 2, 0});
  CHECK(s.players() == 1 && s.palette_color(0, 0) == 0x67BF);
}

void nonsense() {
  u32 r = 12345;
  auto rnd = [&] {
    r ^= r << 13, r ^= r >> 17, r ^= r << 5;
    return r >> 5;
  };
  std::vector<u32> out(size_t(Sgb::kWidth) * Sgb::kHeight);
  std::vector<u16> px(160 * 144);
  for (int round = 0; round < 40; ++round) {
    Sgb s;
    s.reset(true);
    for (int k = 0; k < 60; ++k) {
      std::vector<u8> packet(size_t(1 + rnd() % 7) * 16);
      for (u8& b : packet) b = u8(rnd());
      packet[0] = u8(rnd() % 0x19 << 3 | (rnd() & 7));
      send(s, packet);
      if (rnd() % 4 == 0) for (int i = 0; i < 50; ++i) s.write(u8(rnd()));
      for (u16& p : px) p = u16(rnd());
      for (int f = 0; f < 4; ++f) s.frame(px.data(), rnd() % 8 != 0);
    }
    s.compose(out.data());
    std::vector<u8> state;
    Archive ar(state, Archive::Mode::Save);
    s.serialize(ar);
    for (int i = 0; i < 300; ++i) state[rnd() % state.size()] = u8(rnd());
    Sgb t;
    Archive in(state, Archive::Mode::Load);
    t.serialize(in);
    if (in.ok()) {
      frames(t, px, 70);
      t.compose(out.data());
    }
  }
}

}  // namespace

int main() {
  palettes_and_attributes();
  transfers();
  players_and_silence();
  nonsense();
  return test_exit_code("sgb_test");
}
