// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.
#pragma once
#include "common/types.h"

namespace emu::snes {

// Hardware in a cartridge that this core does not know itself: what is at
// $6000-$7FFF in banks $00-$3F and $80-$BF (the Super Game Boy's chip,
// which lives with the Game Boy core). It keeps its own time and is caught up
// to the CPU's clock before each access and at the end of every line.
// Its state is its owner's to save.
class CartDevice {
 public:
  virtual ~CartDevice() = default;
  virtual void power() = 0;
  virtual void reset(u64 master_clock) = 0;
  virtual void run_until(u64 master_clock) = 0;
  virtual u8 read(u16 addr, u8 open_bus) = 0;
  virtual void write(u16 addr, u8 data) = 0;
};

}  // namespace emu::snes
