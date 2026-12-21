// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include "common/archive.h"
#include "common/types.h"

namespace emu::gb {

// The timer: DIV, TIMA, TMA, TAC ($FF04-$FF07).
//
// DIV is the top byte of a 16-bit counter that counts every clock. TIMA
// counts on the *falling edge* of one of that counter's bits (TAC picks bit
// 9, 3, 5 or 7) ANDed with TAC's enable bit. That is the whole hardware, and
// it explains the quirks programs can see: writing DIV (which clears the
// counter) or changing TAC can make the selected input fall and count once.
// When TIMA overflows it reads $00 for one M-cycle; in the next, TMA is copied
// in and the interrupt is requested. Writing TIMA during the $00 cycle cancels
// the reload; during the reload cycle the write is lost, and writing TMA then
// also lands in TIMA.
class Timer {
 public:
  void reset(u16 counter);
  // One M-cycle (4 clocks). Returns true when the timer interrupt is requested.
  bool tick();

  u8 read(u16 addr) const;
  void write(u16 addr, u8 value);

  u16 counter() const { return counter_; }  // (the serial port and the APU count from it too)

  void serialize(Archive& ar);

 private:
  bool input() const;  // the selected counter bit AND the enable bit
  void count();  // TIMA + 1 (a falling edge)

  u16 counter_ = 0;
  u8 tima_ = 0, tma_ = 0, tac_ = 0xF8;
  bool overflow_ = false;   // TIMA wrapped this cycle: reload in the next
  bool reloading_ = false;  // this cycle copied TMA into TIMA
};

}  // namespace emu::gb
