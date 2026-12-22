// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.
// The whole Super Game Boy (gb/core/super_game_boy.h). First its chip alone,
// then, with the player's dumps (sgb1.rom, sgb2.rom, sgb_boot.bin,
// sgb2_boot.bin in the firmware folder), both programs with a small game
// written here: its packets, colours, a sound effect, code it sends to the
// SNES, the menu, the pads, states. And, if given, real games by their pictures.
//
//   super_game_boy_test [firmware folder] [game.gb model frames crc]...
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

#include "common/tests/test_util.h"
#include "frontend/png.h"
#include "gb/core/gb_console.h"

using namespace emu;
using namespace emu::gb;

namespace {

std::vector<u8> read_file(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

void test_chip() {
  Icd2 c;
  c.power();
  CHECK(!c.running() && c.divider() == 4 && c.read(0x600F, 0) == 0x21 && c.read(0x6002, 0) == 0);
  CHECK(c.read(0x6100, 0x5A) == 0x5A);  // (nothing there)
  CHECK(c.write(0x6003, 0x81) && c.running() && c.divider() == 5 && !c.write(0x6003, 0x91));
  // A packet, bit by bit.
  auto send = [&](const std::array<u8, 16>& p, bool stop_bit) {
    c.write_p1(0x00);
    c.write_p1(0x30);
    for (int i = 0; i < 128; ++i) {
      c.write_p1(p[size_t(i / 8)] >> (i & 7) & 1 ? 0x10 : 0x20);
      c.write_p1(0x30);
    }
    c.write_p1(stop_bit ? 0x10 : 0x20);
    c.write_p1(0x30);
  };
  std::array<u8, 16> p{};
  for (size_t i = 0; i < 16; ++i) p[i] = u8(i * 17 + 3);
  send(p, true);  // (no 0 at the end: not a packet)
  CHECK(c.read(0x6002, 0) == 0);
  send(p, false);
  CHECK(c.read(0x6002, 0) == 1);
  bool same = true;
  for (u16 i = 0; i < 16; ++i) same = same && c.read(u16(0x7000 + i), 0) == p[i];
  CHECK(same && c.read(0x6002, 0) == 0);
  // Players: two (mask 1); the other one's turn when P15 rises.
  c.write(0x6004, 0xFE);  // the first holds Right
  c.write(0x6005, 0x7F);  // the second holds Start
  const u8 first = c.read_p1(0x30);
  c.write_p1(0x10), c.write_p1(0x30);
  CHECK((first ^ c.read_p1(0x30)) == 1);
  if (first != 0x0F) c.write_p1(0x10), c.write_p1(0x30);
  while (c.read_p1(0x30) != 0x0F) c.write_p1(0x10), c.write_p1(0x30);
  CHECK(c.read_p1(0x20) == 0x0E && c.read_p1(0x10) == 0x0F);
  c.write_p1(0x10), c.write_p1(0x30);
  CHECK(c.read_p1(0x30) == 0x0E && c.read_p1(0x20) == 0x0F && c.read_p1(0x10) == 0x07);
  // The picture: a row of tiles fills a buffer, then the next.
  std::vector<u16> line(160);
  for (size_t x = 0; x < 160; ++x) line[x] = u16(x & 3);
  for (int y = 0; y < 8; ++y) c.lcd_line(y, line.data());
  CHECK(c.read(0x6000, 0) == (8 | 1));
  c.write(0x6001, 0);
  CHECK(c.read(0x7800, 0) == 0x55 && c.read(0x7800, 0) == 0x33);
}

// A game that sends `packets` one after the other, then does nothing. Its
// header's logo is the one the program looks for (taken from there).
std::vector<u8> make_game(const std::vector<u8>& program, const std::vector<std::vector<u8>>& packets) {
  std::vector<u8> rom(0x8000);
  static constexpr u8 kLogoStart[4] = {0xCE, 0xED, 0x66, 0x66};
  const auto logo = std::search(program.begin(), program.end(), kLogoStart, kLogoStart + 4);
  if (program.end() - logo >= 48) std::copy_n(logo, 48, &rom[0x104]);
  rom[0x146] = 0x03;
  rom[0x14B] = 0x33;
  u8 sum = 0;
  for (size_t i = 0x134; i < 0x14D; ++i) sum = u8(sum - rom[i] - 1);
  rom[0x14D] = sum;
  rom[0x100] = 0xC3, rom[0x101] = 0x50, rom[0x102] = 0x01;
  static constexpr u8 kCode[] = {
      0xF3, 0x31, 0xFE, 0xFF, 0x3E, 0xE4, 0xE0, 0x47,                    // DI; SP; BGP
      0x16, 0x04, 0x01, 0x00, 0x00, 0x0B, 0x78, 0xB1, 0x20, 0xFB, 0x15, 0x20, 0xF5,  // a wait
      0x21, 0x00, 0x02, 0xFA, 0xFF, 0x01, 0x5F,                          // HL = packets, E = how many
      0xAF, 0xE0, 0x00, 0x3E, 0x30, 0xE0, 0x00, 0x0E, 0x10,              // start; C = 16 bytes
      0x2A, 0x57, 0x06, 0x08,                                            // D = the byte, B = 8 bits
      0xCB, 0x3A, 0x3E, 0x20, 0x30, 0x02, 0x3E, 0x10, 0xE0, 0x00, 0x3E, 0x30, 0xE0, 0x00, 0x05, 0x20, 0xEF,
      0x0D, 0x20, 0xE8, 0x3E, 0x20, 0xE0, 0x00, 0x3E, 0x30, 0xE0, 0x00,  // ... the 0 at the end
      0x01, 0x00, 0x28, 0x0B, 0x78, 0xB1, 0x20, 0xFB, 0x1D, 0x20, 0xCC,  // 4 frames, then the next
      0x18, 0xFE};
  std::copy(std::begin(kCode), std::end(kCode), &rom[0x150]);
  rom[0x1FF] = u8(packets.size());
  for (size_t i = 0; i < packets.size(); ++i) std::copy(packets[i].begin(), packets[i].end(), &rom[0x200 + 16 * i]);
  return rom;
}

struct Heard {
  double snes = 0;
};
void run(GbConsole& c, int frames, Heard* heard = nullptr) {
  std::vector<s16> buf(4096);
  for (int f = 0; f < frames; ++f) {
    c.run_frame();
    while (c.drain_audio(buf.data(), buf.size() / 2)) {}
    if (heard)
      for (s16 s : c.super_game_boy()->snes().audio()) heard->snes += double(s) * s;
  }
}

u32 picture_crc(const VideoFrame& v) {
  u32 crc = ~0u;
  for (int i = 0; i < v.width * v.height; ++i)
    for (int b = 0; b < 24; b += 8) {
      crc ^= (v.pixels[i] >> b) & 0xFF;
      for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    }
  return ~crc;
}

bool start(GbConsole& c, const std::vector<u8>& rom, const std::string& firmware, int model) {
  c.set_firmware_dir(firmware);
  c.set_clock_time(946728000);
  CHECK(c.set_option("super_game_boy", model) && c.set_option("super_program", 2) && c.set_option("super_all", 1));
  c.set_option("super_dual", 1);
  std::string error;
  const bool ok = c.load(rom.data(), rom.size(), error);
  if (!ok) std::printf("%s\n", error.c_str());
  return ok && c.super_game_boy();
}

int option_value(const GbConsole& c, const std::string& id) {
  for (const OptionDesc& o : c.options())
    if (o.id == id) return o.value;
  return -1;
}

void test_program(const std::vector<u8>& program, const std::string& firmware, int model) {
  const std::vector<u8> pal = {0x01, 0x1F, 0x00, 0xE0, 0x03, 0x00, 0x7C, 0xFF, 0x7F};  // colour 0: red
  const std::vector<u8> sound = {0x41, 0x17, 0x00, 0x00, 0x00};
  const std::vector<u8> plain = make_game(program, {pal});
  GbConsole c;
  if (!start(c, plain, firmware, model)) {
    CHECK(false);
    return;
  }
  CHECK(c.ports().size() == 2 && c.ports()[0].devices[0].inputs.size() == 12 && c.system().id == "gb");
  CHECK(c.frame_rate() > 60.0 && c.frame_rate() < 60.2 && option_value(c, "super_program") == 2);
  Heard intro, after;
  run(c, 500, &intro);
  CHECK(intro.snes > 0);  // (its chime)
  run(c, 300, &after);
  CHECK(c.super_game_boy()->icd2().packets() == 13);  // the header twice (it starts the Game Boy a second time), and ours
  CHECK(c.video().width == 256 && c.video().height == 224 && c.video().pixels[100 * 256 + 128] == 0xFF0000);
  // The same game asking for a sound effect.
  GbConsole d;
  Heard effect;
  CHECK(start(d, make_game(program, {pal, sound}), firmware, model));
  run(d, 500);
  run(d, 300, &effect);
  CHECK(effect.snes > after.snes + 1e9);
  // Code for the SNES: stop its NMI, screen off, loop. (DATA_SND twice, JUMP.)
  GbConsole e;
  CHECK(start(e, make_game(program, {pal,
                                     {0x79, 0x00, 0x18, 0x00, 7, 0xE2, 0x20, 0xA9, 0x00, 0x8D, 0x00, 0x42},
                                     {0x79, 0x07, 0x18, 0x00, 5, 0x8D, 0x00, 0x21, 0x80, 0xFE},
                                     {0x91, 0x00, 0x18, 0x00}}),
              firmware, model));
  run(e, 800);
  CHECK(e.video().pixels[100 * 256 + 128] == 0 && e.video().pixels[10 * 256 + 30] == 0);
  // The menu: L + R on the first pad. Its bar covers the bottom of the border.
  const u32 before = picture_crc(c.video());
  InputState s{};
  s.values[10] = s.values[11] = 1;
  c.set_input(0, s);
  run(c, 5);
  c.set_input(0, {});
  run(c, 60);
  CHECK(picture_crc(c.video()) != before);
  // States: from here on, the same again; not for another machine.
  std::vector<u8> state, one, two;
  c.save_state(state);
  run(c, 90);
  c.save_state(one);
  CHECK(c.load_state(state));
  run(c, 90);
  c.save_state(two);
  CHECK(one == two);
  std::vector<u8> cut(state.begin(), state.end() - 1);
  CHECK(!c.load_state(cut) && c.load_state(state));
  GbConsole own;
  std::string error;
  own.set_option("super_game_boy", model);
  CHECK(own.load(plain.data(), plain.size(), error) && !own.super_game_boy() && !own.load_state(state));
  CHECK(option_value(own, "super_program") == 0);
  // The SNES's reset button: the program starts again.
  c.reset();
  run(c, 10);
  CHECK(!c.super_game_boy()->icd2().running());
  run(c, 800);
  CHECK(c.video().pixels[100 * 256 + 128] == 0xFF0000);
}

void test_without_files() {
  std::vector<u8> rom(0x8000);
  rom[0x146] = 0x03, rom[0x14B] = 0x33;
  GbConsole c;
  c.set_firmware_dir("/nowhere");
  c.set_option("super_game_boy", 1);
  c.set_option("super_program", 1);
  std::string error;
  CHECK(c.load(rom.data(), rom.size(), error) && !c.super_game_boy() && c.video().width == 256);
  c.set_option("super_program", 2);  // (a recording made with the program)
  CHECK(!c.load(rom.data(), rom.size(), error) && error.find("sgb1.rom") != std::string::npos);
  c.set_option("super_program", 1);
  c.set_option("super_all", 1);
  rom[0x146] = 0;
  CHECK(c.load(rom.data(), rom.size(), error) && c.video().width == 160);
}

}  // namespace

int main(int argc, char** argv) {
  test_chip();
  test_without_files();
  const std::string firmware = argc > 1 ? argv[1] : "";
  for (int model = 1; model <= 2; ++model) {
    const std::vector<u8> program = read_file(firmware + "/sgb" + std::to_string(model) + ".rom");
    if (SuperGameBoy::identify(program) != model) {
      std::printf("(no sgb%d.rom: only the chip is tested)\n", model);
      continue;
    }
    test_program(program, firmware, model);
    for (int i = 2; i + 3 < argc; i += 4) {
      if (std::atoi(argv[i + 1]) != model) continue;
      const std::vector<u8> rom = read_file(argv[i]);
      GbConsole c(rom.size() > 0x143 && (rom[0x143] & 0x80));
      if (!start(c, rom, firmware, model)) {
        CHECK(false);
        continue;
      }
      run(c, std::atoi(argv[i + 2]));
      const u32 crc = picture_crc(c.video());
      const bool ok = crc == u32(std::strtoul(argv[i + 3], nullptr, 16));
      std::printf("%s, model %d: %08X%s\n", argv[i], model, crc, ok ? "" : " DIFFERENT");
      if (!ok) frontend::write_png("super_game_boy_test.png", c.video().pixels, c.video().width, c.video().height);
      CHECK(ok);
    }
  }
  return test_exit_code("super_game_boy_test");
}
