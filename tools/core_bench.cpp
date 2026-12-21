// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// Not a test: how fast each core runs a game, without a window, sound output or
// pacing. Prints the average as a multiple of the console's real speed, and the
// slowest frame (what decides whether a game stutters on a slow computer).
//
//   core_bench <rom> [<rom>...] [--seconds N] [--firmware dir]
//
// N: emulated seconds, 60 by default. Buttons are pressed now and then, so that
// games leave their title screens. Build in Release: Debug says nothing useful.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "common/core_registry.h"
#include "frontend/cores.h"

int main(int argc, char** argv) {
  using namespace emu;
  using Clock = std::chrono::steady_clock;
  double seconds = 60;
  std::string firmware;
  std::vector<std::string> roms;
  for (int i = 1; i < argc; ++i) {
    if (!std::strcmp(argv[i], "--seconds") && i + 1 < argc) seconds = std::atof(argv[++i]);
    else if (!std::strcmp(argv[i], "--firmware") && i + 1 < argc) firmware = argv[++i];
    else roms.push_back(argv[i]);
  }
  if (roms.empty() || seconds <= 0) {
    std::fprintf(stderr, "usage: %s <rom> [<rom>...] [--seconds N] [--firmware dir]\n", argv[0]);
    return 2;
  }
  CoreRegistry registry;
  frontend::register_cores(registry);
  int failed = 0;
  for (const std::string& path : roms) {
    const std::string name = path.substr(path.find_last_of("/\\") + 1);
    std::ifstream f(path, std::ios::binary);
    const std::vector<u8> rom((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::string error = "cannot read the file";
    const CoreEntry* core = rom.empty() ? nullptr : registry.detect(rom.data(), rom.size(), name, error);
    auto console = core ? core->create() : nullptr;
    if (console) console->set_firmware_dir(firmware);
    if (!console || !console->load(rom.data(), rom.size(), error)) {
      std::fprintf(stderr, "%s: %s\n", name.c_str(), error.c_str());
      ++failed;
      continue;
    }
    const int frames = std::max(1, static_cast<int>(seconds * console->frame_rate()));
    std::vector<s16> sound(4096 * 2);
    double total = 0, slowest = 0;
    for (int n = 0; n < frames; ++n) {
      InputState in;
      if (n % 60 < 4) in.values[static_cast<size_t>(4 + n / 60 % 4)] = 1;
      console->set_input(0, in);
      const auto start = Clock::now();
      console->run_frame();
      while (console->drain_audio(sound.data(), sound.size() / 2) > 0) {
      }
      const double t = std::chrono::duration<double>(Clock::now() - start).count();
      total += t;
      slowest = std::max(slowest, t);
    }
    std::printf("%-5s %6.1fx  (%.2f ms a frame, slowest %.2f ms)  %s\n", console->system().id.c_str(),
                frames / console->frame_rate() / total, total * 1000 / frames, slowest * 1000, name.c_str());
  }
  return failed ? 1 : 0;
}
