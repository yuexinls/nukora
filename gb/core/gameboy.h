// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <array>
#include <string>
#include <vector>

#include "common/archive.h"
#include "common/types.h"
#include "gb/core/cartridge.h"
#include "gb/core/sm83.h"
#include "gb/core/timer.h"

namespace emu::gb {

// The Game Boy: the SM83 and everything on its bus.
//
// The CPU drives: each of its M-cycles first advances the rest of the console
// by that cycle (timer, serial, the screen's line counter), then makes the
// access, so a read sees the hardware as it is at that cycle.
//
// M28 has what the CPU test ROMs need: the cartridge (no MBC, MBC1), work RAM,
// high RAM, interrupts, the timer and the serial port (no partner: it shifts in
// 1s, and what is sent is kept for tests). The screen is only its line counter
// (LY, the V-blank interrupt), and the sound registers are plain storage; M30
// and M31 replace them.
class GameBoy final : public Sm83::Bus {
 public:
  static constexpr int kCyclesPerFrame = 70224 / 4;  // M-cycles: 154 lines x 456 dots

  GameBoy() : cpu_(*this) {}

  bool load(const std::vector<u8>& rom, std::string& error);
  // Power-on, then the state the DMG boot ROM leaves when it hands over at
  // $0100 (registers, the timer's counter, LCDC on).
  void power_on();

  void run_frame();  // one frame's worth of M-cycles
  void run_cycles(u64 m_cycles);
  u64 cycles() const { return cycles_; }

  Sm83& cpu() { return cpu_; }
  Cartridge& cartridge() { return cart_; }
  // Every byte sent through the serial port since power-on (test ROMs print there).
  const std::string& serial_output() const { return serial_out_; }

  u8 peek(u16 addr);  // a CPU read without the cycle (debugging, tests)

  void serialize(Archive& ar);

  // Sm83::Bus
  u8 read(u16 addr) override;
  void write(u16 addr, u8 value) override;
  void idle(u16 addr) override;
  u8 pending_interrupts() override { return u8(ie_ & if_ & 0x1F); }
  void acknowledge_interrupt(int bit) override { if_ = u8(if_ & ~(1 << bit)); }

 private:
  enum Interrupt : u8 { VBlank = 0x01, Stat = 0x02, TimerIrq = 0x04, Serial = 0x08, Joypad = 0x10 };

  void tick();  // one M-cycle of everything but the CPU
  u8 read_io(u16 addr);
  void write_io(u16 addr, u8 value);

  Cartridge cart_;
  Sm83 cpu_;
  Timer timer_;
  std::array<u8, 0x2000> vram_{};
  std::array<u8, 0x2000> wram_{};
  std::array<u8, 0xA0> oam_{};
  std::array<u8, 0x7F> hram_{};
  std::array<u8, 0x80> io_{};  // registers not modelled yet: stored, read back
  u8 ie_ = 0, if_ = 0;
  u8 p1_ = 0x30;  // joypad select bits
  // Serial
  u8 sb_ = 0, sc_ = 0, serial_bits_ = 0;
  std::string serial_out_;
  // The screen's line counter (M30 replaces it with the PPU)
  u16 dot_ = 0;
  u8 ly_ = 0;
  u64 cycles_ = 0;
};

}  // namespace emu::gb
