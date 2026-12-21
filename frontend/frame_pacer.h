// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <algorithm>
#include "common/types.h"

namespace emu::frontend {

// Decides how long to wait after each frame so that frames come out at a
// steady rate. Pure arithmetic: the caller supplies the clock, so it is trivial
// to test.
class FramePacer {
 public:
  // NTSC NES: 1789772.727 CPU cycles/s over 29780.5 cycles/frame = 60.0988 Hz.
  static constexpr u64 kNtscFramePeriodNs = 16639263;  // exactly 16639263.49 (was 16639267 before M10)
  // If the program falls this many frames behind (window dragged, debugger,
  // laptop sleep) it does not try to catch up by running flat out.
  static constexpr u64 kMaxLagFrames = 3;

  explicit FramePacer(u64 period_ns = kNtscFramePeriodNs) : period_(period_ns) {}

  void reset() { started_ = false; }

  // Call once per frame, right after the frame has been produced. Returns how
  // many nanoseconds to wait before starting the next one (0 if running late).
  u64 next_wait(u64 now) {
    if (!started_) {
      started_ = true;
      deadline_ = now;
    }
    deadline_ += period_;
    if (deadline_ > now) return deadline_ - now;
    if (now - deadline_ > kMaxLagFrames * period_) deadline_ = now;
    return 0;
  }

 private:
  u64 period_;
  u64 deadline_ = 0;
  bool started_ = false;
};

// The emulation thread's own clock beside the display's ticks (display sync):
// when to run a step if no tick has come. The ticks lead as long as they are no
// more than kSlack slower than the console: a 60 Hz screen runs a 60.0988 Hz
// console at 60 on purpose (frames_for_vsync), and a step slipped in between
// would be a skipped frame. Below that (Windows' snipping tool: ~50 a second)
// or with no ticks at all, it steps half a period after the step was due.
class SyncClock {
 public:
  static constexpr u64 kSlackPerMille = 5;  // (above frames_for_vsync's 0.4%)

  SyncClock(u64 period_ns, u64 now) : period_(period_ns + period_ns * kSlackPerMille / 1000), due_(now) {}

  // Right after a step: the latest time to wait for a tick.
  u64 deadline(u64 now) {
    due_ += period_;
    // Ticks run ahead: the lead is capped, but at two periods, not one. A late
    // tick right after a step of our own is a lead of up to 1.5 periods that
    // has to be remembered, or the game runs too fast (66 fps on 50 ticks).
    if (due_ > now + 2 * period_) due_ = now + 2 * period_;
    if (due_ + kMaxLag * period_ < now) due_ = now;  // a long stall: no burst afterwards
    // (whatever the lead, no more than 1.5 periods without a picture)
    return std::min(due_, now + period_) + period_ / 2;
  }
  void restart(u64 now) { due_ = now; }

 private:
  static constexpr u64 kMaxLag = 4;
  u64 period_;
  u64 due_;  // when the next step is due
};

}  // namespace emu::frontend
