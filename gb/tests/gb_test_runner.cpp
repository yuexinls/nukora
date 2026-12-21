// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// Runs a Game Boy test ROM and reads its verdict.
//
//   gb_test_runner <rom> [--seconds N] [--quiet]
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
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "gb/core/gameboy.h"

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: %s <rom> [--seconds N] [--quiet]\n", argv[0]);
    return 2;
  }
  double seconds = 60;
  bool quiet = false;
  for (int i = 2; i < argc; ++i) {
    if (std::strcmp(argv[i], "--seconds") == 0 && i + 1 < argc) seconds = std::atof(argv[++i]);
    else if (std::strcmp(argv[i], "--quiet") == 0) quiet = true;
  }
  std::ifstream in(argv[1], std::ios::binary);
  if (!in) {
    std::fprintf(stderr, "cannot open %s\n", argv[1]);
    return 2;
  }
  const std::vector<emu::u8> rom((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  emu::gb::GameBoy gb;
  std::string error;
  if (!gb.load(rom, error)) {
    std::fprintf(stderr, "%s: %s\n", argv[1], error.c_str());
    return 2;
  }
  const int frames = int(seconds * 4194304.0 / 70224.0);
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
  const double emulated = frame * 70224.0 / 4194304.0;
  if (verdict == 1) {
    std::printf("\n%s: passed (%.1f emulated s)\n", argv[1], emulated);
    return 0;
  }
  std::printf("\n%s: %s after %.1f emulated s\n", argv[1],
              verdict == -1 ? "FAILED" : gb.cpu().locked() ? "CPU locked up" : "no verdict", emulated);
  return 1;
}
