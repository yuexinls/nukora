// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <string>
#include <vector>

#include "common/archive.h"
#include "common/types.h"

namespace emu::gb {

// A Game Boy cartridge: the header at $0100-$014F, the ROM, the RAM, and the
// memory bank controller (MBC) that maps them into $0000-$7FFF and $A000-$BFFF.
// M28: no MBC and MBC1. (M29: MBC1 multicarts, MBC2, MBC3 with its clock, MBC5.)
class Cartridge {
 public:
  enum class Mbc : u8 { None, Mbc1 };

  bool load(const std::vector<u8>& rom, std::string& error);
  void reset();  // the MBC's registers to their power-on values

  u8 read_rom(u16 addr) const;
  void write_rom(u16 addr, u8 value);  // (MBC registers)
  u8 read_ram(u16 addr) const;         // $A000-$BFFF
  void write_ram(u16 addr, u8 value);

  Mbc mbc() const { return mbc_; }
  u8 type() const { return rom_.size() > 0x147 ? rom_[0x147] : 0; }  // the header's cartridge type byte
  bool cgb_flag() const { return rom_.size() > 0x143 && (rom_[0x143] & 0x80); }  // works on a CGB
  bool cgb_only() const { return rom_.size() > 0x143 && rom_[0x143] == 0xC0; }
  std::string title() const;
  bool has_battery() const { return battery_; }
  std::vector<u8>& ram() { return ram_; }
  const std::vector<u8>& rom() const { return rom_; }

  void serialize(Archive& ar);

 private:
  std::vector<u8> rom_, ram_;
  Mbc mbc_ = Mbc::None;
  bool battery_ = false;
  // MBC1
  bool ram_enable_ = false;
  u8 bank1_ = 1;  // 5 bits: the ROM bank at $4000 (0 reads as 1)
  u8 bank2_ = 0;  // 2 bits: RAM bank, or ROM bits 5-6
  u8 mode_ = 0;   // 1: bank2 also applies to $0000-$3FFF and to RAM
};

}  // namespace emu::gb
