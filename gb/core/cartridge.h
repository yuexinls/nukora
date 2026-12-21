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

namespace emu::gb {

// A Game Boy cartridge: the header at $0100-$014F, the ROM, the RAM, and the
// memory bank controller (MBC) that maps them into $0000-$7FFF and $A000-$BFFF.
//
//  - MBC1: 5-bit ROM bank + a 2-bit register that is either ROM bits 5-6 or the
//    RAM bank; in mode 1 it also applies to $0000-$3FFF and to RAM. Multicarts
//    (MBC1M: 1 MiB, a second Nintendo logo at $40104) wire only 4 ROM bits.
//  - MBC2: 4-bit ROM bank; 512 x 4 bits of RAM inside the chip (the top nibble
//    reads 1), mirrored over $A000-$BFFF. Address bit 8 picks the register.
//  - MBC3: 7-bit ROM bank (8 for the MBC30), RAM banks 0-3 (0-7), and the
//    real-time clock (registers $08-$0C, latched by writing 0 then 1).
//  - MBC5: 9-bit ROM bank (bank 0 allowed), 16 RAM banks; on rumble carts
//    bit 3 of the RAM bank register drives the motor instead.
//
// The clock counts emulated time (a recording replays it exactly). Its state
// is kept with the battery save in the common format (VBA-M, BGB, mGBA: the
// RAM, then 48 bytes: five 32-bit registers, the five latched ones, a 64-bit
// Unix time). save_data() is that whole block, for the frontend to keep as
// the .sav file; "the file follows the state": the footer is rewritten when
// the game sets or latches the clock and once a minute, and a footer that
// changed under the core (the frontend loaded a file) is taken in, the clock
// moved on by the time that passed since it was written.
class Cartridge {
 public:
  enum class Mbc : u8 { None, Mbc1, Mbc2, Mbc3, Mbc5 };

  bool load(const std::vector<u8>& rom, std::string& error);
  void reset();  // the MBC's registers to their power-on values (RAM and clock kept)

  u8 read_rom(u16 addr) const;
  void write_rom(u16 addr, u8 value);  // (MBC registers)
  u8 read_ram(u16 addr) const;         // $A000-$BFFF
  void write_ram(u16 addr, u8 value);
  // One M-cycle of the clock's crystal (32768 Hz, independent of CGB double
  // speed: the console calls this per single-speed M-cycle).
  void tick_rtc() {
    if (!has_rtc_) return;
    if (++host_cycles_ >= kRtcCyclesPerSecond) host_cycles_ = 0, ++host_time_;
    if (!(rtc_.days_high & 0x40) && ++rtc_cycles_ >= kRtcCyclesPerSecond) rtc_second();
  }

  Mbc mbc() const { return mbc_; }
  u8 type() const { return rom_.size() > 0x147 ? rom_[0x147] : 0; }  // the header's cartridge type byte
  bool cgb_flag() const { return rom_.size() > 0x143 && (rom_[0x143] & 0x80); }  // works on a CGB
  bool cgb_only() const { return rom_.size() > 0x143 && rom_[0x143] == 0xC0; }
  bool multicart() const { return multicart_; }
  std::string title() const;
  const std::vector<u8>& rom() const { return rom_; }

  bool has_battery() const { return battery_; }
  bool has_rtc() const { return has_rtc_; }
  bool has_rumble() const { return rumble_; }
  bool rumble_motor() const { return rumble_ && (ram_bank_ & 0x08); }
  // The battery-backed block: RAM, then the clock footer (48 bytes) if any.
  u8* save_data() { return save_.data(); }
  size_t save_size() const { return save_.size(); }
  size_t ram_size() const { return ram_size_; }
  // Where in save_data() the RAM bank at $A000 starts now; ram_size() if none
  // is there (no RAM, or a clock register selected).
  size_t ram_bank_offset() const;
  // The host's time (Unix seconds) at power-on; the clock's footer counts on
  // from it in emulated seconds. Call before the frontend fills save_data().
  void set_host_time(s64 now);
  // Takes in a footer the frontend changed (call once a frame; cheap).
  void sync_save();

  void serialize(Archive& ar);

 private:
  static constexpr u32 kRtcCyclesPerSecond = 4194304 / 4;

  struct Rtc {  // (all u8: no padding)
    u8 seconds = 0, minutes = 0, hours = 0, days_low = 0, days_high = 0;  // days_high: bit 0 day 8, 6 halt, 7 carry
  };
  void rtc_second();
  void rtc_advance(s64 seconds);  // (a whole number of seconds while the game was off)
  void write_footer();
  u8& ram_at(size_t i) { return save_[i % ram_size_]; }
  u8 ram_at(size_t i) const { return save_[i % ram_size_]; }
  bool ram_enabled() const { return mbc_ == Mbc::None || ram_enable_; }
  size_t rom_banks() const { return rom_.size() / 0x4000; }

  std::vector<u8> rom_;
  std::vector<u8> save_;  // RAM (ram_size_ bytes), then the clock footer
  size_t ram_size_ = 0;
  std::array<u8, 48> footer_shadow_{};  // the footer as last written
  Mbc mbc_ = Mbc::None;
  bool battery_ = false, has_rtc_ = false, rumble_ = false, multicart_ = false, mbc30_ = false;

  bool ram_enable_ = false;
  u16 rom_bank_ = 1;  // MBC1: bank1 (5 bits); MBC2/3/5: the whole $4000 bank
  u8 ram_bank_ = 0;   // MBC1: bank2 (2 bits); MBC3: RAM bank or RTC register ($08-$0C); MBC5: 4 bits
  u8 mode_ = 0;       // MBC1 mode
  u8 latch_last_ = 0xFF;  // MBC3: the last value written to $6000-$7FFF
  Rtc rtc_, latched_;
  u32 rtc_cycles_ = 0;    // M-cycles into the current second
  s64 host_time_ = 0;     // the footer's "now": the host's time at power-on + emulated seconds
  u32 host_cycles_ = 0;   // M-cycles into the current host second
};

}  // namespace emu::gb
