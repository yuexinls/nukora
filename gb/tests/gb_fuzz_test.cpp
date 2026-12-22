// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// Nothing a file holds may crash the Game Boy core: random code under every
// cartridge type and size the header can claim, on both models; save states
// cut short or with bytes changed (refused, or loaded, then run); battery
// files of garbage; every option switched while it runs. The checks are few:
// what counts is not crashing, best run with the address and undefined
// behaviour sanitizers (-DCMAKE_CXX_FLAGS="-fsanitize=address,undefined").
//
//   gb_fuzz_test [rounds]     (300 by default)
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "common/tests/test_util.h"
#include "gb/core/gb_console.h"

using namespace emu;

namespace {

struct Random {  // (the same numbers on every machine)
  u32 s;
  u32 next() {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
  }
  u32 below(u32 n) { return next() % n; }
};

void run(gb::GbConsole& c, Random& r, int frames) {
  std::vector<s16> sound(4096);
  for (int f = 0; f < frames; ++f) {
    InputState in;
    for (int k = 0; k < 12; ++k) in.values[size_t(k)] = s16(r.below(4) == 0);
    c.set_input(0, in);
    c.run_frame();
    while (c.drain_audio(sound.data(), sound.size() / 2) > 0) {
    }
  }
}

}  // namespace

int main(int argc, char** argv) {
  const int rounds = argc > 1 ? std::atoi(argv[1]) : 300;
  static const u8 kTypes[] = {0x00, 0x01, 0x02, 0x03, 0x05, 0x06, 0x08, 0x09, 0x0F, 0x10, 0x11, 0x12,
                              0x13, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x0B, 0x20, 0x22, 0xFC, 0xFF};
  int loaded = 0, states_taken = 0, states_refused = 0;
  for (int n = 0; n < rounds; ++n) {
    Random r{u32(n) * 2654435761u + 1};
    // Odd sizes too: nothing says a file is a whole number of banks.
    std::vector<u8> rom(r.below(8) == 0 ? r.below(0x9000) : size_t(0x8000) << r.below(5));
    for (u8& b : rom) b = u8(r.next() >> 11);
    const bool color = r.below(2) == 1;
    if (rom.size() > 0x150) {
      rom[0x143] = color ? (r.below(2) ? 0x80 : 0xC0) : 0;
      rom[0x147] = r.below(16) == 0 ? u8(r.next()) : kTypes[r.below(sizeof kTypes)];
      if (r.below(3) == 0) rom[0x146] = 0x03, rom[0x14B] = 0x33;  // (made for the Super Game Boy)
      rom[0x148] = u8(r.below(10));
      rom[0x149] = u8(r.below(8));
      if (r.below(2)) {  // often: a start that turns interrupts on and jumps into the random code
        const u8 start[] = {0xFB, 0x3E, u8(r.next()), 0xE0, 0xFF, 0xC3, u8(r.next()), u8(1 + r.below(0x7E))};
        for (size_t i = 0; i < sizeof start; ++i) rom[0x100 + i] = start[i];
      }
    }
    gb::GbConsole c(color);
    c.set_clock_time(946728000);
    c.set_option("super_game_boy", int(r.below(3)));
    c.set_option("super_dual", int(r.below(2)));
    if (argc > 2 && r.below(4) == 0) {  // (a firmware folder: the whole Super Game Boy, its program meeting garbage)
      c.set_firmware_dir(argv[2]);
      c.set_option("super_game_boy", 1 + int(r.below(2)));
      c.set_option("super_program", 1);
      c.set_option("super_all", 1);
    }
    std::string error;
    if (!c.load(rom.data(), rom.size(), error)) {
      CHECK(!error.empty());
      continue;
    }
    ++loaded;
    for (const MemoryRegion& m : c.memory_regions())
      if (m.persistent && r.below(2))
        for (size_t i = 0; i < m.size; ++i) m.data[i] = u8(r.next() >> 7);  // a battery file of garbage
    run(c, r, c.super_game_boy() ? 250 : 4);  // (its program takes a while to start the Game Boy)
    for (const OptionDesc& o : c.options()) c.set_option(o.id, int(r.below(u32(o.choices.size()))));
    c.set_read_patches({{r.below(0x8000), u8(r.next()), -1}, {r.below(0x10000), 1, 2}});
    run(c, r, 2);

    std::vector<u8> good;
    c.save_state(good);
    for (int k = 0; k < 6; ++k) {
      std::vector<u8> bad = good;
      if (k == 0) bad.resize(r.below(u32(bad.size())));
      else if (k == 1) bad.push_back(0);
      else
        for (u32 i = 0, changes = 1 + r.below(k == 5 ? 4000 : 40); i < changes; ++i)
          bad[13 + r.below(u32(bad.size()) - 13)] = u8(r.next() >> 9);  // (past magic, version, game, model)
      if (c.load_state(bad)) {
        ++states_taken;
        CHECK(k > 1);  // cut or lengthened: always refused
        run(c, r, 2);
      } else {
        ++states_refused;
      }
      CHECK(c.load_state(good));
    }
    c.reset();
    run(c, r, 1);
  }
  std::printf("%d ROMs, %d ran; damaged states: %d loaded, %d refused\n", rounds, loaded, states_taken, states_refused);
  CHECK(loaded > rounds / 2);
  return test_exit_code("gb_fuzz_test");
}
