// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <array>
#include <string>
#include <vector>

#include "common/console.h"
#include "common/archive.h"
#include "common/types.h"
#include "gb/core/apu.h"
#include "gb/core/cartridge.h"
#include "gb/core/ppu.h"
#include "gb/core/icd2.h"
#include "gb/core/sgb.h"
#include "gb/core/sm83.h"
#include "gb/core/timer.h"

namespace emu::gb {

// The Game Boy: the SM83 and everything on its bus.
//
// The CPU drives: each of its M-cycles first advances the rest of the console
// by that cycle (timer, serial, the screen's line counter), then makes the
// access, so a read sees the hardware as it is at that cycle.
//
// Here: the cartridge and its MBC, work and high RAM, interrupts, the timer,
// the serial port (no partner: it shifts in 1s, and what is sent is kept for
// tests), OAM DMA, the joypad, the optional boot ROM, the PPU and the APU.
//
// The Game Boy Color (Model::Cgb): 32 KiB of work RAM in 8 banks (SVBK), two
// VRAM banks (VBK), double speed (KEY1 + STOP: the CPU, timer, serial and OAM
// DMA run twice as fast; the PPU, APU and cartridge clock keep real time),
// HDMA (general: all at once; H-blank: 16 bytes at each visible line's
// H-blank), colour palettes, the undocumented registers $FF72-$FF75. A Color
// game runs in CGB mode; with the CGB boot ROM, a DMG game runs in the
// compatibility mode the boot ROM sets (KEY0) with the palette it picks.
class GameBoy final : public Sm83::Bus {
 public:
  static constexpr int kCyclesPerFrame = 70224 / 4;  // M-cycles: 154 lines x 456 dots

  // (Sgb, Sgb2: the Game Boy inside a Super Game Boy, talking to sgb().)
  enum class Model : u8 { Dmg, Cgb, Sgb, Sgb2 };

  GameBoy() : cpu_(*this) {}

  void set_model(Model m) { model_ = m; }  // (before load / power_on)
  Model model() const { return model_; }
  bool is_sgb() const { return model_ == Model::Sgb || model_ == Model::Sgb2; }
  Sgb& sgb() { return sgb_; }
  // Joined to a Super Game Boy's real chip (gb/core/super_game_boy.h) instead of
  // sgb(): the joypad port and the picture are its, and the boot ROM runs.
  void attach(Icd2* icd) { icd_ = icd; }
  bool cgb_mode() const { return ppu_.cgb_mode(); }
  bool double_speed() const { return double_speed_; }

  enum Button : u8 {
    Right = 0x01, Left = 0x02, Up = 0x04, Down = 0x08, A = 0x10, B = 0x20, Select = 0x40, Start = 0x80,
  };

  bool load(const std::vector<u8>& rom, std::string& error);
  // The boot ROM: the DMG's (256 bytes) or the CGB's (2304 bytes, for the CGB
  // model), or empty for none. Takes effect at the next power_on(); false
  // (and none kept) if the size is wrong.
  bool set_boot_rom(const std::vector<u8>& boot);
  bool has_boot_rom() const { return !boot_rom_.empty(); }
  // Power-on. With a boot ROM it runs from $0000 (the logo); without, the
  // console starts in the state the DMG boot ROM leaves at $0100 (registers,
  // the timer's counter, the I/O registers).
  void power_on();

  void set_buttons(u8 pressed) { set_buttons(0, pressed); }
  void set_buttons(int player, u8 pressed);  // (players 1-3: the Super Game Boy's)
  // Button bits; a press can raise the joypad interrupt and end STOP
  // How much of the last frame the rumble motor was on (0-1; MBC5 rumble carts).
  float rumble() const { return rumble_level_; }

  // Until the PPU finishes a frame (V-blank starts), or a frame's time with
  // the LCD off.
  void run_frame();
  void run_cycles(u64 m_cycles);
  u64 cycles() const { return cycles_; }

  Sm83& cpu() { return cpu_; }
  u8* wram() { return wram_.data(); }
  u8* hram() { return hram_.data(); }
  Ppu& ppu() { return ppu_; }
  Apu& apu() { return apu_; }
  Cartridge& cartridge() { return cart_; }
  // Every byte sent through the serial port since power-on (test ROMs print there).
  const std::string& serial_output() const { return serial_out_; }

  // Game Genie style cheats on the CPU's cartridge ROM reads ($0000-$7FFF); see
  // Console::set_read_patches. (Not part of the machine: not in states.)
  void set_read_patches(std::vector<Console::ReadPatch> patches) { patches_ = std::move(patches); }
  // The work RAM bank at $D000 now (1-7; always 1 on the DMG).
  int wram_bank() const { return svbk_ ? svbk_ : 1; }

  u8 peek(u16 addr);  // a CPU read without the cycle (debugging, tests)

  void serialize(Archive& ar);

  // Sm83::Bus
  u8 read(u16 addr) override;
  void write(u16 addr, u8 value) override;
  void idle(u16 addr) override;
  u8 pending_interrupts() override { return u8(ie_ & if_ & 0x1F); }
  void acknowledge_interrupt(int bit) override { if_ = u8(if_ & ~(1 << bit)); }
  void stop() override;

 private:
  enum Interrupt : u8 { VBlank = 0x01, Stat = 0x02, TimerIrq = 0x04, Serial = 0x08, Joypad = 0x10 };

  void boot_vram();  // (the logo, without a boot ROM)
  void tick();  // one M-cycle of everything but the CPU (and the HDMA it may start)
  void tick_hardware();
  void hdma_block();  // 16 bytes, the CPU stopped meanwhile
  u8 wram_read(u16 addr) const { return wram_[wram_index(addr)]; }
  size_t wram_index(u16 addr) const {
    const size_t a = addr & 0x1FFF;
    return a < 0x1000 ? a : size_t(svbk_ ? svbk_ : 1) * 0x1000 + (a - 0x1000);
  }
  u8 read_io(u16 addr);
  void write_io(u16 addr, u8 value);
  u8 joypad_lines() const;  // P1's low nibble: 0 = pressed, for the selected groups
  void update_joypad(u8 before);
  u8 dma_source_read(u16 addr);  // what OAM DMA reads (no blocking)
  // Which bus an address is on, for OAM DMA's conflicts: 0 none (HRAM, I/O,
  // OAM), 1 the external bus (cartridge, WRAM), 2 the video RAM bus.
  static int bus_of(u16 addr);

  Cartridge cart_;
  Sm83 cpu_;
  Timer timer_;
  Ppu ppu_;
  Apu apu_;
  Sgb sgb_;
  Icd2* icd_ = nullptr;
  std::vector<Console::ReadPatch> patches_;
  std::array<u8, 0x8000> wram_{};  // (the DMG uses banks 0 and 1)
  std::array<u8, 0x7F> hram_{};
  std::array<u8, 0x80> io_{};  // registers not modelled yet: stored, read back
  u8 ie_ = 0, if_ = 0;
  std::vector<u8> boot_rom_;
  bool boot_mapped_ = false;
  u8 p1_ = 0x30;  // joypad select bits
  std::array<u8, 4> buttons_{};  // per player
  // OAM DMA: a write to $FF46 starts it two M-cycles later (or restarts it:
  // the old transfer keeps going until then); then one byte per M-cycle for
  // 160 cycles, while OAM is unavailable to the CPU.
  u8 dma_reg_ = 0xFF;
  u8 dma_delay_ = 0;      // cycles until the requested transfer starts
  u16 dma_next_src_ = 0;
  bool dma_active_ = false;
  u8 dma_index_ = 0;
  u16 dma_src_ = 0;
  u8 dma_value_ = 0xFF;   // the byte being moved (what a conflicting CPU read sees)
  u32 rumble_cycles_ = 0;
  float rumble_level_ = 0;
  // Serial
  u8 sb_ = 0, sc_ = 0, serial_bits_ = 0;
  std::string serial_out_;
  u64 cycles_ = 0;
  // CGB
  Model model_ = Model::Dmg;
  bool double_speed_ = false;
  u8 key0_ = 0, key1_ = 0;
  u8 svbk_ = 0;
  u16 speed_switch_wait_ = 0;  // M-cycles the CPU stays stopped for a speed switch
  u16 hdma_src_ = 0, hdma_dst_ = 0;
  u8 hdma_blocks_ = 0;     // blocks left - 1 (FF55's low 7 bits)
  bool hdma_active_ = false;  // an H-blank DMA is running
  bool hdma_done_ = true;
  u8 ff72_ = 0, ff73_ = 0, ff74_ = 0, ff75_ = 0, rp_ = 0;
  bool half_ = false;  // (double speed: every other M-cycle is a real-time one)
};

}  // namespace emu::gb
