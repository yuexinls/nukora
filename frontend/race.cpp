// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "frontend/race.h"

#include <cmath>
#include <memory>

#include "common/patch.h"
#include "common/version.h"
#include "frontend/session.h"

namespace emu::frontend {

RaceCheck check_race(const CoreRegistry& registry, const std::vector<u8>& game, const std::string& game_file_name,
                     const Movie& movie, const std::string& firmware_dir, const std::function<bool(u64)>& progress) {
  RaceCheck out;
  auto problem = [&](const std::string& p) { out.problems.push_back(p); };
  if (movie.race.rules <= 0) {
    problem("This is an ordinary recording, not a race");
    return out;
  }
  if (movie.race.rules > kRaceRules) {
    problem("It was made under newer race rules: check it with a newer Nukora");
    return out;
  }
  if (crc32(game.data(), game.size()) != movie.image_crc || game.size() != movie.image_size) {
    problem("It is of another game, or another version of it (it was made with " + movie.game_name + ")");
    return out;
  }
  std::string error;
  const CoreEntry* entry = registry.detect(game.data(), game.size(), game_file_name, error);
  if (!entry || entry->info.id != movie.system_id) {
    problem("The game cannot be started" + (error.empty() ? std::string() : ": " + error));
    return out;
  }

  // The rules.
  const u64 frames = movie.frame_count();
  if (movie.race.finish == 0 || movie.race.finish != frames) problem("It has no finish");
  if (movie.clock_time != Session::kMovieClock) problem("The cartridge's clock did not start at the usual time");
  u64 last = 0;
  for (const auto& [name, frame] : movie.race.splits) {
    if (frame <= last || frame >= frames) {
      problem("Its splits are out of order");
      break;
    }
    last = frame;
  }
  const std::unique_ptr<Console> console = entry->create();
  for (const OptionDesc& o : console->options())
    for (const auto& [id, value] : movie.core_options)
      if (o.needs_reload && id == o.id && value != o.value) problem("A console setting is not the standard one: " + o.name);

  // The replay (as Session::load_game and frame_input do it).
  console->set_clock_time(movie.clock_time);
  for (const auto& [id, value] : movie.core_options) console->set_option(id, value);
  console->set_firmware_dir(firmware_dir);
  if (!console->load(game.data(), game.size(), error)) {
    problem("The game cannot be started: " + error);
    return out;
  }
  const std::vector<PortDesc> ports = console->ports();
  bool same_pads = movie.devices.size() == ports.size();
  std::vector<DeviceDesc> devices;
  for (size_t p = 0; same_pads && p < ports.size(); ++p) {
    const int d = movie.devices[p];
    same_pads = d >= 0 && d < static_cast<int>(ports[p].devices.size()) &&
                movie.input_counts[p] == static_cast<int>(ports[p].devices[static_cast<size_t>(d)].inputs.size());
    if (!same_pads) break;
    console->plug(static_cast<int>(p), d);
    devices.push_back(ports[p].devices[static_cast<size_t>(d)]);
  }
  if (!same_pads) {
    problem("Its controllers are not ones this console has");
    return out;
  }
  // Where each port's directions are, for what no controller can do.
  struct Cross {
    int up = -1, down = -1, left = -1, right = -1;
  };
  std::vector<Cross> crosses(devices.size());
  for (size_t p = 0; p < devices.size(); ++p)
    for (size_t i = 0; i < devices[p].inputs.size(); ++i) {
      const InputDesc& in = devices[p].inputs[i];
      if (in.axis || in.roles.empty()) continue;
      Cross& c = crosses[p];
      if (in.roles[0] == Role::Up) c.up = static_cast<int>(i);
      if (in.roles[0] == Role::Down) c.down = static_cast<int>(i);
      if (in.roles[0] == Role::Left) c.left = static_cast<int>(i);
      if (in.roles[0] == Role::Right) c.right = static_cast<int>(i);
    }

  const size_t stride = movie.stride();
  std::vector<s16> sound(2 * 4096);
  std::vector<u8> state;
  size_t next = 0;
  bool impossible = false, odd_value = false, ended_checked = false;
  for (u64 f = 0; f < frames; ++f) {
    const s16* row = &movie.frames[static_cast<size_t>(f) * stride];
    if (static_cast<u16>(row[0]) & Movie::kReset) console->reset();
    size_t k = 1;
    for (size_t p = 0; p < devices.size(); ++p) {
      InputState in{};
      for (size_t i = 0; i < devices[p].inputs.size(); ++i) {
        in.values[i] = row[k++];
        odd_value |= !devices[p].inputs[i].axis && in.values[i] != 0 && in.values[i] != 1;
      }
      auto held = [&](int i) { return i >= 0 && in.values[static_cast<size_t>(i)] != 0; };
      const Cross& c = crosses[p];
      impossible |= (held(c.up) && held(c.down)) || (held(c.left) && held(c.right));
      console->set_input(static_cast<int>(p), in);
    }
    console->run_frame();
    while (console->drain_audio(sound.data(), sound.size() / 2) > 0) {
    }
    out.frames = f + 1;
    while (next < movie.checkpoints.size() && movie.checkpoints[next].first < f + 1) ++next;
    if (next < movie.checkpoints.size() && movie.checkpoints[next].first == f + 1) {
      state.clear();
      console->save_state(state);
      if (crc32(state.data(), state.size()) != movie.checkpoints[next].second) {
        const u64 from = next ? movie.checkpoints[next - 1].first : 0;
        std::string p = "The replay does not match the run, from between " + Movie::format_time(from, movie.frame_rate) +
                        " and " + Movie::format_time(f + 1, movie.frame_rate);
        if (movie.program != std::string("Nukora ") + kNukoraVersion)
          p += " (it was made with " + movie.program + ", this is Nukora " + kNukoraVersion + ": check it with the same version)";
        problem(p);
        return out;
      }
      ended_checked = f + 1 == frames;
      ++next;
    }
    if (progress && f % 60 == 59 && !progress(f + 1)) {
      out.cancelled = true;
      return out;
    }
  }
  if (frames > 0 && !ended_checked) problem("The end of the run has no checksum");
  // (A run without the ones between proves the same: the end depends on every frame before it.)
  if (movie.frame_rate <= 0 || std::abs(movie.frame_rate - console->frame_rate()) > 0.001) problem("Its frame rate is not this console's");
  if (impossible) problem("Opposite directions are pressed together, which no controller can do");
  if (odd_value) problem("Its inputs are not ones a controller gives");
  out.valid = out.problems.empty();
  return out;
}

}  // namespace emu::frontend
