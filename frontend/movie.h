// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <string>
#include <utility>
#include <vector>

#include "common/console.h"
#include "common/types.h"

namespace emu::frontend {

// An input recording (a ".nkr" file): a run from a clean power-on, frame by
// frame, that replays exactly. It holds what decides the run (the game, the
// core options, the controllers, a cartridge clock's start time) and what
// checks it (the console's state checksum every kCheckpointFrames frames and
// at the end), so a replay that drifts says where.
//
// Layout (little-endian): "NUKOMOVI", u16 version (1), u32 length + header text
// ("key=value" lines), u32 count + checkpoints (u64 frame, u32 CRC-32 of the
// console's saved state after that frame), u64 frames, then the frames
// run-length encoded: (u32 run, then one frame: `stride()` s16 values) until
// all frames are given. A frame is a flags word (bit 0: the reset button was
// pressed before it) and, port by port, the device's input values.
struct Movie {
  static constexpr int kVersion = 1;
  static constexpr u64 kCheckpointFrames = 600;
  static constexpr u16 kReset = 1;

  // What decides the run.
  std::string system_id;
  std::string game_name;
  u32 image_crc = 0;  // the image the console loaded (patches and mods applied)
  u64 image_size = 0;
  s64 clock_time = 0;  // a cartridge clock's start (seconds since 1970, local)
  std::vector<std::pair<std::string, int>> core_options;
  std::vector<int> devices;       // plugged, per port
  std::vector<int> input_counts;  // values per frame, per port
  // About it.
  std::string author;
  std::string program;  // "Nukora <version>"
  u64 created = 0;      // Unix time
  double frame_rate = 0;

  // A race (frontend/race.h): a run under the race rules, with what its runner
  // marked. The recording ends at the finish.
  struct Race {
    int rules = 0;  // the rules' version; 0: not a race
    std::vector<std::pair<std::string, u64>> splits;  // (name, frames since power-on), in order; the finish not among them
    u64 finish = 0;     // frames; 0: never finished
    // As the runner's computer measured them (nothing in the replay can prove these):
    u64 real_ms = 0;    // from the start to the finish on a clock
    u64 paused_ms = 0;  // of which paused
    u32 pauses = 0;
  };
  static constexpr size_t kMaxSplits = 200;
  Race race;

  std::vector<std::pair<u64, u32>> checkpoints;  // (frame, state CRC)
  std::vector<s16> frames;                       // stride() values per frame

  size_t stride() const;
  u64 frame_count() const { return stride() ? frames.size() / stride() : 0; }
  // The emulated time of `frames` frames, as h:mm:ss.mmm (or m:ss.mmm).
  static std::string format_time(u64 frames, double frame_rate);

  std::vector<u8> serialize() const;
  // Recordings come from other people: anything out of bounds is refused.
  // `header_only`: without the frames (frame_count() is then 0).
  bool parse(const std::vector<u8>& file, std::string& error, bool header_only = false);
};

}  // namespace emu::frontend
