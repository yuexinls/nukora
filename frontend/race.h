// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <functional>
#include <string>
#include <vector>

#include "common/core_registry.h"
#include "frontend/movie.h"

namespace emu::frontend {

// Races: a run from power-on under fixed rules, recorded (Session::start_race)
// so that anybody with the game can check it.
//
// The rules (version 1): the game's file as it is, from a clean power-on with
// blank battery memory and the cartridge clock at Session::kMovieClock; every
// option that changes how a console behaves (OptionDesc::needs_reload) as a new
// console has it, so what only changes the picture or sound is free; no save
// states, cheats, mods or fast-forward (a recording has no way to hold any of them).
// Pauses are allowed and counted. Reset is part of the run.
//
// A check can prove that these inputs, on this game, give this time. It cannot
// prove that a person pressed them, nor where a game is over: the runner
// marks the finish, a judge looks at it.
constexpr int kRaceRules = 1;

struct RaceCheck {
  bool valid = false;
  std::vector<std::string> problems;  // why not; for people
  u64 frames = 0;                     // replayed
  bool cancelled = false;
};

// Replays a run on a console of its own, as fast as it goes, and checks it
// against the rules. `progress` hears the frames done; false stops.
RaceCheck check_race(const CoreRegistry& registry, const std::vector<u8>& game, const std::string& game_file_name,
                     const Movie& movie, const std::string& firmware_dir,
                     const std::function<bool(u64)>& progress = {});

}  // namespace emu::frontend
