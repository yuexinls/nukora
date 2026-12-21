// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "gb/core/timer.h"

namespace emu::gb {

namespace {
constexpr int kInputBit[4] = {9, 3, 5, 7};  // TAC 0: 4096 Hz, 1: 262144 Hz, 2: 65536 Hz, 3: 16384 Hz
}

void Timer::reset(u16 counter) {
  counter_ = counter;
  tima_ = tma_ = 0;
  tac_ = 0xF8;
  overflow_ = reloading_ = false;
}

bool Timer::input() const { return (tac_ & 0x04) && ((counter_ >> kInputBit[tac_ & 3]) & 1); }

void Timer::count() {
  if (++tima_ == 0) overflow_ = true;
}

bool Timer::tick() {
  bool irq = false;
  reloading_ = false;
  if (overflow_) {
    overflow_ = false;
    tima_ = tma_;
    reloading_ = true;
    irq = true;
  }
  const bool before = input();
  counter_ = u16(counter_ + 4);
  if (before && !input()) count();
  return irq;
}

u8 Timer::read(u16 addr) const {
  switch (addr) {
    case 0xFF04: return u8(counter_ >> 8);
    case 0xFF05: return tima_;
    case 0xFF06: return tma_;
    default: return u8(tac_ | 0xF8);
  }
}

void Timer::write(u16 addr, u8 value) {
  switch (addr) {
    case 0xFF04: {  // DIV: any write clears the whole counter
      const bool before = input();
      counter_ = 0;
      if (before) count();
      break;
    }
    case 0xFF05:
      if (reloading_) break;  // (the reload wins)
      tima_ = value;
      overflow_ = false;      // written in the $00 cycle: no reload, no interrupt
      break;
    case 0xFF06:
      tma_ = value;
      if (reloading_) tima_ = value;
      break;
    default: {
      // TAC: switching off, or to a bit that is low, can count once. And
      // switching on in the very M-cycle the newly selected bit fell still
      // counts that edge, unless the old setting already did (mooneye's
      // rapid_toggle).
      const u16 prev = u16(counter_ - 4);
      auto in = [&](u8 tac, u16 counter) { return (tac & 0x04) && ((counter >> kInputBit[tac & 3]) & 1); };
      const u8 old = tac_;
      tac_ = u8(value | 0xF8);
      if (in(old, counter_) && !in(tac_, counter_)) count();
      if (in(tac_, prev) && !in(tac_, counter_) && !(in(old, prev) && !in(old, counter_))) count();
      break;
    }
  }
}

void Timer::serialize(Archive& ar) {
  ar.io(counter_);
  ar.io(tima_);
  ar.io(tma_);
  ar.io(tac_);
  ar.io(overflow_);
  ar.io(reloading_);
}

}  // namespace emu::gb
