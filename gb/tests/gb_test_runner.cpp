// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// Runs a Game Boy test ROM and reads its verdict.
//
//   gb_test_runner <rom> [--seconds N] [--quiet] [--expect ref.png] [--png out.png]
//                  [--keys down,down,a] [--crc HEX] [--model dmg|cgb|sgb|sgb2] [--boot file]
//
// blargg's ROMs print their results through the serial port and end with
// "Passed" or "Failed" (cpu_instrs prints one line per sub-test, then
// "Passed all tests"); the ones that only draw on the screen also leave it in
// cartridge RAM: $A001-$A003 = DE B0 61, $A000 = $80 while running, then the
// result code (0 = passed), and the text from $A004. The run stops at the
// verdict, or after N emulated
// seconds (default 60) with a failure.
//
// mooneye's ROMs end by executing LD B,B with the Fibonacci numbers 3, 5, 8,
// 13, 21, 34 in B, C, D, E, H, L for a pass, or $42 in all six for a failure,
// then loop; the registers are checked after every frame.
//
// --expect: the verdict is the screen instead, compared pixel by pixel with a
// reference screenshot (the DMG shades as $FF, $AA, $55, $00), once the ROM
// has executed LD B,B (dmg-acid2, mealybug-tearoom: the next finished frame)
// or, for ROMs that never do, at the end of the given time. --png writes the
// last frame. --keys presses buttons in turn (half a second apart, held for
// 6 frames), for menus such as rtc3test's. --crc: the verdict is the CRC-32 of
// the screen's shades after the given time (a regression check for games,
// whose right picture no test ROM states). The model: the CGB for Color-only
// ROMs, else the DMG, unless --model says (sgb: the picture with its border, 256 x 224).
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "common/tests/png_read.h"
#include "frontend/png.h"
#include "gb/core/gameboy.h"

namespace {
std::vector<emu::u32> screen(emu::gb::GameBoy& gb) {
  if (gb.is_sgb()) {
    std::vector<emu::u32> px(size_t(emu::gb::Sgb::kWidth) * emu::gb::Sgb::kHeight);
    gb.sgb().compose(px.data());
    return px;
  }
  static const emu::u32 kShades[4] = {0xFFFFFF, 0xAAAAAA, 0x555555, 0x000000};
  std::vector<emu::u32> px(160 * 144);
  for (size_t i = 0; i < px.size(); ++i) {
    const emu::u16 v = gb.ppu().frame()[i];
    if (gb.ppu().cgb_hardware()) {  // (the references' conversion: X << 3 | X >> 2)
      const emu::u32 r = v & 31, g = (v >> 5) & 31, b = (v >> 10) & 31;
      px[i] = (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
    } else {
      px[i] = kShades[v & 3];
    }
  }
  return px;
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: %s <rom> [--seconds N] [--quiet]\n", argv[0]);
    return 2;
  }
  double seconds = 60;
  bool quiet = false;
  std::string expect, png_out;
  std::vector<emu::u8> keys;
  std::string model, boot_file;
  unsigned long want_crc = 0;
  bool check_crc = false;
  for (int i = 2; i < argc; ++i) {
    if (std::strcmp(argv[i], "--seconds") == 0 && i + 1 < argc) seconds = std::atof(argv[++i]);
    else if (std::strcmp(argv[i], "--quiet") == 0) quiet = true;
    else if (std::strcmp(argv[i], "--expect") == 0 && i + 1 < argc) expect = argv[++i];
    else if (std::strcmp(argv[i], "--png") == 0 && i + 1 < argc) png_out = argv[++i];
    else if (std::strcmp(argv[i], "--model") == 0 && i + 1 < argc) model = argv[++i];
    else if (std::strcmp(argv[i], "--boot") == 0 && i + 1 < argc) boot_file = argv[++i];
    else if (std::strcmp(argv[i], "--crc") == 0 && i + 1 < argc) want_crc = std::strtoul(argv[++i], nullptr, 16), check_crc = true;
    else if (std::strcmp(argv[i], "--keys") == 0 && i + 1 < argc) {
      std::string list = argv[++i];
      for (size_t at = 0; at <= list.size();) {
        const size_t comma = std::min(list.find(',', at), list.size());
        const std::string k = list.substr(at, comma - at);
        using B = emu::gb::GameBoy::Button;
        const emu::u8 bit = k == "a" ? B::A : k == "b" ? B::B : k == "start" ? B::Start : k == "select" ? B::Select
                          : k == "up" ? B::Up : k == "down" ? B::Down : k == "left" ? B::Left : k == "right" ? B::Right : 0;
        if (!bit) {
          std::fprintf(stderr, "unknown key %s\n", k.c_str());
          return 2;
        }
        keys.push_back(bit);
        at = comma + 1;
      }
    }
  }
  std::ifstream in(argv[1], std::ios::binary);
  if (!in) {
    std::fprintf(stderr, "cannot open %s\n", argv[1]);
    return 2;
  }
  const std::vector<emu::u8> rom((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  emu::gb::GameBoy gb;
  const bool color_flag = rom.size() > 0x143 && rom[0x143] == 0xC0;
  if (model == "sgb" || model == "sgb2") gb.set_model(model == "sgb" ? emu::gb::GameBoy::Model::Sgb : emu::gb::GameBoy::Model::Sgb2);
  else gb.set_model(model == "cgb" || (model.empty() && color_flag) ? emu::gb::GameBoy::Model::Cgb : emu::gb::GameBoy::Model::Dmg);
  std::string error;
  if (!boot_file.empty()) {  // (a boot ROM to run first: dmg_boot.bin or cgb_boot.bin)
    std::ifstream bf(boot_file, std::ios::binary);
    std::vector<emu::u8> boot((std::istreambuf_iterator<char>(bf)), std::istreambuf_iterator<char>());
    if (boot.empty()) {
      std::fprintf(stderr, "cannot read %s\n", boot_file.c_str());
      return 2;
    }
    gb.set_boot_rom(boot);
  }
  if (!gb.load(rom, error)) {
    std::fprintf(stderr, "%s: %s\n", argv[1], error.c_str());
    return 2;
  }
  const int frames = int(seconds * 4194304.0 / 70224.0);
  if (check_crc) {  // a game: the screen's CRC after the time (with --keys pressed on the way)
    for (int f = 0; f < frames; ++f) {
      emu::u8 held = 0;
      for (size_t k = 0; k < keys.size(); ++k)
        if (f >= 60 + int(k) * 60 && f < 66 + int(k) * 60) held = keys[k];
      gb.set_buttons(held);
      gb.run_frame();
    }
    emu::u32 crc = ~0u;
    const std::vector<emu::u32> composed = gb.is_sgb() ? screen(gb) : std::vector<emu::u32>{};
    for (size_t i = 0; i < (gb.is_sgb() ? composed.size() : 160 * 144); ++i) {  // (sgb: the whole picture's colours)
      crc ^= gb.is_sgb() ? composed[i] : gb.ppu().frame()[i];
      for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    }
    crc = ~crc;
    if (!png_out.empty()) {
      const std::vector<emu::u32> px = screen(gb);
      emu::frontend::write_png(png_out, px.data(), gb.is_sgb() ? 256 : 160, gb.is_sgb() ? 224 : 144);
    }
    std::printf("%s: screen CRC %08X%s\n", argv[1], crc, crc == want_crc ? " (as expected)" : "");
    return crc == want_crc ? 0 : 1;
  }
  if (!expect.empty()) {  // the screen decides
    std::vector<emu::u32> want;
    int w = 0, h = 0;
    if (!png_read::load(expect, want, w, h) || w != 160 || h != 144) {
      std::fprintf(stderr, "cannot read %s\n", expect.c_str());
      return 2;
    }
    bool done = false;
    for (int f = 0; f < frames && !done; ++f) {
      emu::u8 held = 0;
      for (size_t k = 0; k < keys.size(); ++k)
        if (f >= 30 + int(k) * 30 && f < 36 + int(k) * 30) held = keys[k];
      gb.set_buttons(held);
      const emu::u64 end = gb.cycles() + emu::gb::GameBoy::kCyclesPerFrame;
      while (gb.cycles() < end && !done) {
        const auto& r = gb.cpu().regs();
        if (!gb.cpu().halted() && gb.peek(r.pc) == 0x40) done = true;  // LD B,B
        gb.cpu().step();
      }
    }
    if (done) gb.run_frame(), gb.run_frame();  // (the frame being drawn, then a whole one)
    const std::vector<emu::u32> got = screen(gb);
    if (!png_out.empty()) emu::frontend::write_png(png_out, got.data(), gb.is_sgb() ? 256 : 160, gb.is_sgb() ? 224 : 144);
    int diff = 0;
    for (size_t i = 0; i < got.size(); ++i) diff += (got[i] & 0xFFFFFF) != (want[i] & 0xFFFFFF);
    if (diff == 0) {
      std::printf("%s: passed (the screen matches)\n", argv[1]);
      return 0;
    }
    std::printf("%s: FAILED: %d pixels differ from %s\n", argv[1], diff, expect.c_str());
    return 1;
  }
  int verdict = 0;  // 1 passed, -1 failed
  int frame = 0;
  for (; frame < frames && verdict == 0; ++frame) {
    gb.run_frame();
    const std::string& out = gb.serial_output();
    const auto& r = gb.cpu().regs();
    if (out.find("Passed") != std::string::npos) verdict = 1;
    else if (out.find("Failed") != std::string::npos) verdict = -1;
    else if (gb.peek(0xA001) == 0xDE && gb.peek(0xA002) == 0xB0 && gb.peek(0xA003) == 0x61 && gb.peek(0xA000) != 0x80)
      verdict = gb.peek(0xA000) == 0 ? 1 : -1;
    else if (r.b == 3 && r.c == 5 && r.d == 8 && r.e == 13 && r.h == 21 && r.l == 34) verdict = 1;
    else if (r.b == 0x42 && r.c == 0x42 && r.d == 0x42 && r.e == 0x42 && r.h == 0x42 && r.l == 0x42) verdict = -1;
    if (gb.cpu().locked()) break;
  }
  if (verdict == -1) {  // let it finish printing which test failed
    for (int i = 0; i < 120; ++i) gb.run_frame();
  }
  std::string text = gb.serial_output();
  if (text.empty() && gb.peek(0xA001) == 0xDE) {  // (the cartridge RAM's copy)
    for (emu::u16 a = 0xA004; a < 0xC000; ++a) {
      const char c = char(gb.peek(a));
      if (!c) break;
      text += c;
    }
  }
  if (!quiet || verdict != 1) std::printf("%s", text.c_str());
  if (!png_out.empty()) {
    const std::vector<emu::u32> px = screen(gb);
    emu::frontend::write_png(png_out, px.data(), gb.is_sgb() ? 256 : 160, gb.is_sgb() ? 224 : 144);
  }
  const double emulated = frame * 70224.0 / 4194304.0;
  if (verdict == 1) {
    std::printf("\n%s: passed (%.1f emulated s)\n", argv[1], emulated);
    return 0;
  }
  std::printf("\n%s: %s after %.1f emulated s\n", argv[1],
              verdict == -1 ? "FAILED" : gb.cpu().locked() ? "CPU locked up" : "no verdict", emulated);
  return 1;
}
