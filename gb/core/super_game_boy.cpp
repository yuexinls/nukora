// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.
#include "gb/core/super_game_boy.h"

namespace emu::gb {

int SuperGameBoy::identify(const std::vector<u8>& rom) {
  if (rom.size() < 0x8000 || rom.size() % 0x8000) return 0;
  const std::string title(rom.begin() + 0x7FC0, rom.begin() + 0x7FD5);
  if (title.rfind("Super GAMEBOY2", 0) == 0) return 2;
  return title.rfind("Super GAMEBOY", 0) == 0 ? 1 : 0;
}

bool SuperGameBoy::load(std::vector<u8> program, GameBoy& game, bool second, std::string& error) {
  gb_ = &game;
  second_ = second;
  gb_->attach(&icd_);
  snes_.set_device(this);
  return snes_.load(std::move(program), error, snes::Region::Ntsc);
}

void SuperGameBoy::power() {
  icd_.power();
  gb_->power_on();
  clock_ = part_ = ahead_ = 0;
}

void SuperGameBoy::reset() { snes_.reset(); }

void SuperGameBoy::reset(u64 master_clock) {  // (the button reaches the chip: the Game Boy is held again)
  run_until(master_clock);
  icd_.power();
  gb_->power_on();
  part_ = ahead_ = 0;
}

// (The Game Boy's sound registers are off while it is held: Apu::tick() makes silence.)
void SuperGameBoy::write(u16 addr, u8 data) {
  if (icd_.write(addr, data)) {
    gb_->power_on();
    part_ = ahead_ = 0;
  }
}

// The Game Boy's M-cycles in the master clocks since: 4 x the divider each on
// the first model; on the second they come from a 20.97152 MHz crystal, which
// is 2883584/2953125 of the SNES's 21.4772727 MHz.
void SuperGameBoy::run_until(u64 master_clock) {
  if (master_clock <= clock_) return;
  const u64 passed = master_clock - clock_;
  clock_ = master_clock;
  constexpr u64 kUnit = 2953125, kCrystal = 2883584;
  part_ += passed * (second_ ? kCrystal : kUnit);
  const u64 cycle = u64(4 * icd_.divider()) * kUnit;
  u64 due = part_ / cycle;
  part_ %= cycle;
  if (!icd_.running()) {  // (held in reset: only silence goes on)
    while (due--) gb_->apu().tick();
    return;
  }
  if (due <= ahead_) {
    ahead_ -= due;
    return;
  }
  due -= ahead_;
  const u64 end = gb_->cycles() + due;
  while (gb_->cycles() < end) gb_->cpu().step();
  ahead_ = gb_->cycles() - end;
}

void SuperGameBoy::run_frame() { snes_.run_frame(); }

void SuperGameBoy::serialize(Archive& ar) {
  snes_.serialize(ar);
  icd_.serialize(ar);
  ar.io(clock_);
  ar.io(part_);
  ar.io(ahead_);
  gb_->serialize(ar);
  ar.require(clock_ <= snes_.cpu().clock() && snes_.cpu().clock() - clock_ < snes::Apu::kMaxLag);
  ar.require(part_ < u64(36) * 2953125 && ahead_ < 1000);
}

}  // namespace emu::gb
