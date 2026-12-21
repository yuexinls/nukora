// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// Not a test: plays a Game Boy ROM for a while through GbConsole and writes
// what it sounds like to a WAV file (48 kHz stereo), for listening.
//
//   gb_play <rom> <seconds> <out.wav> [--keys start,a,a] [--every N]
//
// --keys presses buttons in turn, one every --every frames (default 60),
// starting after a second, each held for 6 frames.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "gb/core/gb_console.h"

using namespace emu;

int main(int argc, char** argv) {
  if (argc < 4) {
    std::fprintf(stderr, "usage: %s <rom> <seconds> <out.wav> [--keys start,a] [--every N]\n", argv[0]);
    return 2;
  }
  const double seconds = std::atof(argv[2]);
  std::vector<int> keys;  // input indices (gb_pad order: Right Left Up Down A B Select Start)
  int every = 60;
  for (int i = 4; i < argc; ++i) {
    if (!std::strcmp(argv[i], "--every") && i + 1 < argc) every = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--keys") && i + 1 < argc) {
      const std::string list = argv[++i];
      static const char* names[] = {"right", "left", "up", "down", "a", "b", "select", "start"};
      for (size_t at = 0; at <= list.size();) {
        const size_t comma = std::min(list.find(',', at), list.size());
        const std::string k = list.substr(at, comma - at);
        int idx = -1;
        for (int n = 0; n < 8; ++n)
          if (k == names[n]) idx = n;
        if (idx < 0) {
          std::fprintf(stderr, "unknown key %s\n", k.c_str());
          return 2;
        }
        keys.push_back(idx);
        at = comma + 1;
      }
    }
  }
  std::ifstream in(argv[1], std::ios::binary);
  const std::vector<u8> rom((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  gb::GbConsole c;
  std::string error;
  if (!c.load(rom.data(), rom.size(), error)) {
    std::fprintf(stderr, "%s\n", error.c_str());
    return 1;
  }
  std::vector<s16> pcm;
  std::vector<s16> buf(4096 * 2);
  const int frames = int(seconds * c.frame_rate());
  int peak = 0;
  for (int f = 0; f < frames; ++f) {
    InputState st;
    for (size_t k = 0; k < keys.size(); ++k)
      if (f >= 60 + int(k) * every && f < 66 + int(k) * every) st.values[size_t(keys[k])] = 1;
    c.set_input(0, st);
    c.run_frame();
    for (size_t n; (n = c.drain_audio(buf.data(), buf.size() / 2)) > 0;) pcm.insert(pcm.end(), buf.begin(), buf.begin() + long(n * 2));
  }
  for (s16 v : pcm) peak = std::max(peak, std::abs(int(v)));
  std::ofstream out(argv[3], std::ios::binary);
  auto u32le = [&](u32 v) { for (int i = 0; i < 4; ++i) out.put(char(v >> (8 * i))); };
  auto u16le = [&](u16 v) { out.put(char(v)); out.put(char(v >> 8)); };
  const u32 bytes = u32(pcm.size() * 2);
  out.write("RIFF", 4); u32le(36 + bytes); out.write("WAVEfmt ", 8);
  u32le(16); u16le(1); u16le(2); u32le(48000); u32le(48000 * 4); u16le(4); u16le(16);
  out.write("data", 4); u32le(bytes);
  out.write(reinterpret_cast<const char*>(pcm.data()), std::streamsize(bytes));
  std::printf("%s: %.1f s, %zu samples, peak %d\n", argv[3], double(pcm.size() / 2) / 48000.0, pcm.size() / 2, peak);
  return 0;
}
