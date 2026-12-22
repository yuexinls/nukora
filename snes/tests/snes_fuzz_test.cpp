// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.
// Damaged SNES save states: refused, or loaded and run; never a crash. (Best
// run in a build with EMU_SANITIZE.)   snes_fuzz_test [rounds]
#include <cstdio>
#include <cstdlib>

#include "common/tests/test_util.h"
#include "snes/core/snes_console.h"
#include "snes/tests/snes_rom_builder.h"

using namespace emu;

int main(int argc, char** argv) {
  const int rounds = argc > 1 ? std::atoi(argv[1]) : 400;
  u32 s = 2463534242u;
  auto below = [&](u32 n) {
    s ^= s << 13, s ^= s >> 17, s ^= s << 5;
    return s % n;
  };
  snes::testing::RomBuilder b;
  b.native();
  b.sta(0x2100, 0x0F);
  b.sta(0x2105, 0x07);
  b.sta(0x212C, 0x1F);
  b.sta(0x4200, 0x81);
  b.loop();
  snes::SnesConsole c;
  std::string error;
  CHECK(c.load(b.rom.data(), b.rom.size(), error));
  std::vector<s16> sound(4096);
  auto run = [&](int frames) {
    for (int f = 0; f < frames; ++f) {
      c.run_frame();
      while (c.drain_audio(sound.data(), sound.size() / 2)) {}
    }
  };
  run(5);
  std::vector<u8> good;
  c.save_state(good);
  int taken = 0, refused = 0;
  for (int n = 0; n < rounds; ++n) {
    std::vector<u8> bad = good;
    if (n % 16 == 0) bad.resize(below(u32(bad.size())));
    else {
      // The memories are most of a state: aim at the registers after them half of the time.
      const u32 tail = n & 1 ? 12000 : u32(bad.size()) - 12;
      for (u32 i = 0, changes = 1 + below(n % 5 == 0 ? 2000 : 12); i < changes; ++i)
        bad[bad.size() - 1 - below(tail)] = u8(below(256));
    }
    if (c.load_state(bad)) {
      ++taken;
      run(2);
    } else {
      ++refused;
    }
    CHECK(c.load_state(good));
  }
  std::printf("damaged states: %d loaded, %d refused\n", taken, refused);
  CHECK(taken > 0 && refused > 0);
  return test_exit_code("snes_fuzz_test");
}
