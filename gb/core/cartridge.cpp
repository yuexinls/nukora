// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "gb/core/cartridge.h"

#include <cstdio>

namespace emu::gb {

namespace {
size_t ram_size(u8 code) {
  switch (code) {
    case 0x02: return 8 * 1024;
    case 0x03: return 32 * 1024;
    case 0x04: return 128 * 1024;
    case 0x05: return 64 * 1024;
    default: return 0;  // (0x01, 2 KiB, was never used by a released game)
  }
}
}  // namespace

bool Cartridge::load(const std::vector<u8>& rom, std::string& error) {
  if (rom.size() < 0x8000 || rom.size() % 0x4000 != 0) {
    error = "not a Game Boy ROM (the size should be a multiple of 16 KiB, at least 32 KiB)";
    return false;
  }
  const u8 type = rom[0x147];
  switch (type) {
    case 0x00: case 0x08: case 0x09: mbc_ = Mbc::None; break;
    case 0x01: case 0x02: case 0x03: mbc_ = Mbc::Mbc1; break;
    default: {
      char buf[96];
      std::snprintf(buf, sizeof buf, "this cartridge type ($%02X) is not supported yet", type);
      error = buf;
      return false;
    }
  }
  battery_ = type == 0x03 || type == 0x09;
  rom_ = rom;
  ram_.assign(ram_size(rom[0x149]), 0xFF);
  reset();
  return true;
}

void Cartridge::reset() {
  ram_enable_ = false;
  bank1_ = 1;
  bank2_ = 0;
  mode_ = 0;
}

std::string Cartridge::title() const {
  std::string t;
  for (size_t i = 0x134; i < 0x144 && i < rom_.size() && rom_[i] >= 0x20 && rom_[i] < 0x7F; ++i)
    t += char(rom_[i]);
  return t;
}

u8 Cartridge::read_rom(u16 addr) const {
  size_t bank = 0;
  if (mbc_ == Mbc::Mbc1) {
    bank = addr < 0x4000 ? (mode_ ? size_t(bank2_) << 5 : 0) : (size_t(bank2_) << 5 | bank1_);
  } else if (addr >= 0x4000) {
    bank = 1;
  }
  const size_t offset = (bank * 0x4000 + (addr & 0x3FFF)) % rom_.size();
  return rom_[offset];
}

void Cartridge::write_rom(u16 addr, u8 value) {
  if (mbc_ != Mbc::Mbc1) return;
  switch (addr >> 13) {
    case 0: ram_enable_ = (value & 0x0F) == 0x0A; break;
    case 1: bank1_ = u8(value & 0x1F) ? u8(value & 0x1F) : 1; break;
    case 2: bank2_ = u8(value & 0x03); break;
    default: mode_ = u8(value & 1); break;
  }
}

u8 Cartridge::read_ram(u16 addr) const {
  if (ram_.empty() || (mbc_ == Mbc::Mbc1 && !ram_enable_)) return 0xFF;
  const size_t bank = (mbc_ == Mbc::Mbc1 && mode_) ? bank2_ : 0;
  return ram_[(bank * 0x2000 + (addr & 0x1FFF)) % ram_.size()];
}

void Cartridge::write_ram(u16 addr, u8 value) {
  if (ram_.empty() || (mbc_ == Mbc::Mbc1 && !ram_enable_)) return;
  const size_t bank = (mbc_ == Mbc::Mbc1 && mode_) ? bank2_ : 0;
  ram_[(bank * 0x2000 + (addr & 0x1FFF)) % ram_.size()] = value;
}

void Cartridge::serialize(Archive& ar) {
  ar.io(ram_);
  ar.io(ram_enable_);
  ar.io(bank1_);
  ar.io(bank2_);
  ar.io(mode_);
}

}  // namespace emu::gb
