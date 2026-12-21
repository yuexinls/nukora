// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "gb/core/cartridge.h"

#include <cstdio>
#include <algorithm>
#include <cstring>

namespace emu::gb {

namespace {

size_t header_ram_size(u8 code) {
  switch (code) {
    case 0x02: return 8 * 1024;
    case 0x03: return 32 * 1024;
    case 0x04: return 128 * 1024;
    case 0x05: return 64 * 1024;
    default: return 0;  // (0x01, 2 KiB, was never used by a released game)
  }
}

const char* unsupported_name(u8 type) {
  switch (type) {
    case 0x0B: case 0x0C: case 0x0D: return "MMM01";
    case 0x20: return "MBC6";
    case 0x22: return "MBC7";
    case 0xFC: return "Pocket Camera";
    case 0xFD: return "TAMA5";
    case 0xFE: return "HuC3";
    case 0xFF: return "HuC1";
    default: return nullptr;
  }
}

void put32(std::vector<u8>& out, u32 v) {
  for (int i = 0; i < 4; ++i) out.push_back(u8(v >> (8 * i)));
}
u64 get_le(const u8* p, int bytes) {
  u64 v = 0;
  for (int i = bytes - 1; i >= 0; --i) v = v << 8 | p[i];
  return v;
}

}  // namespace

bool Cartridge::load(const std::vector<u8>& rom, std::string& error) {
  if (rom.size() < 0x8000 || rom.size() % 0x4000 != 0) {
    error = "not a Game Boy ROM (the size should be a multiple of 16 KiB, at least 32 KiB)";
    return false;
  }
  const u8 type = rom[0x147];
  battery_ = has_rtc_ = rumble_ = multicart_ = mbc30_ = false;
  switch (type) {
    case 0x00: case 0x08: mbc_ = Mbc::None; break;
    case 0x09: mbc_ = Mbc::None, battery_ = true; break;
    case 0x01: case 0x02: mbc_ = Mbc::Mbc1; break;
    case 0x03: mbc_ = Mbc::Mbc1, battery_ = true; break;
    case 0x05: mbc_ = Mbc::Mbc2; break;
    case 0x06: mbc_ = Mbc::Mbc2, battery_ = true; break;
    case 0x0F: case 0x10: mbc_ = Mbc::Mbc3, battery_ = has_rtc_ = true; break;
    case 0x11: case 0x12: mbc_ = Mbc::Mbc3; break;
    case 0x13: mbc_ = Mbc::Mbc3, battery_ = true; break;
    case 0x19: case 0x1A: mbc_ = Mbc::Mbc5; break;
    case 0x1B: mbc_ = Mbc::Mbc5, battery_ = true; break;
    case 0x1C: case 0x1D: mbc_ = Mbc::Mbc5, rumble_ = true; break;
    case 0x1E: mbc_ = Mbc::Mbc5, rumble_ = battery_ = true; break;
    default: {
      char buf[96];
      if (const char* name = unsupported_name(type))
        std::snprintf(buf, sizeof buf, "this cartridge's chip (%s) is not supported yet", name);
      else
        std::snprintf(buf, sizeof buf, "this cartridge type ($%02X) is not supported yet", type);
      error = buf;
      return false;
    }
  }
  rom_ = rom;
  ram_size_ = mbc_ == Mbc::Mbc2 ? 512 : header_ram_size(rom[0x149]);
  if (mbc_ == Mbc::Mbc3 && (rom.size() > 2 * 1024 * 1024 || ram_size_ > 32 * 1024)) mbc30_ = true;  // (Pocket Monsters Crystal, JP)
  save_.assign(ram_size_ + (has_rtc_ ? 48 : 0), 0xFF);
  // MBC1M: a 1 MiB MBC1 cart whose bank $10 starts with another Nintendo logo.
  if (mbc_ == Mbc::Mbc1 && rom.size() == 1024 * 1024 &&
      std::memcmp(&rom[0x40104], &rom[0x104], 0x30) == 0)
    multicart_ = true;
  rtc_ = latched_ = Rtc{};
  rtc_cycles_ = host_cycles_ = 0;
  host_time_ = 0;
  if (has_rtc_) write_footer();
  reset();
  return true;
}

void Cartridge::reset() {
  ram_enable_ = false;
  rom_bank_ = 1;
  ram_bank_ = 0;
  mode_ = 0;
  latch_last_ = 0xFF;
}

std::string Cartridge::title() const {
  std::string t;
  for (size_t i = 0x134; i < 0x144 && i < rom_.size() && rom_[i] >= 0x20 && rom_[i] < 0x7F; ++i) t += char(rom_[i]);
  return t;
}

u8 Cartridge::read_rom(u16 addr) const {
  size_t bank = 0;
  switch (mbc_) {
    case Mbc::None: bank = addr >= 0x4000; break;
    case Mbc::Mbc1: {
      const int shift = multicart_ ? 4 : 5;
      const size_t low = multicart_ ? (rom_bank_ & 0x0F) : rom_bank_;
      bank = addr < 0x4000 ? (mode_ ? size_t(ram_bank_) << shift : 0) : (size_t(ram_bank_) << shift | low);
      break;
    }
    default: bank = addr < 0x4000 ? 0 : rom_bank_; break;
  }
  return rom_[(bank % rom_banks()) * 0x4000 + (addr & 0x3FFF)];
}

void Cartridge::write_rom(u16 addr, u8 value) {
  switch (mbc_) {
    case Mbc::None: return;
    case Mbc::Mbc1:
      switch (addr >> 13) {
        case 0: ram_enable_ = (value & 0x0F) == 0x0A; break;
        case 1: rom_bank_ = (value & 0x1F) ? u16(value & 0x1F) : 1; break;  // (5 bits checked for zero, even on MBC1M)
        case 2: ram_bank_ = u8(value & 0x03); break;
        default: mode_ = u8(value & 1); break;
      }
      return;
    case Mbc::Mbc2:
      if (addr >= 0x4000) return;
      if (addr & 0x100) rom_bank_ = (value & 0x0F) ? u16(value & 0x0F) : 1;
      else ram_enable_ = (value & 0x0F) == 0x0A;
      return;
    case Mbc::Mbc3:
      switch (addr >> 13) {
        case 0: ram_enable_ = (value & 0x0F) == 0x0A; break;
        case 1: {
          const u8 bank = u8(value & (mbc30_ ? 0xFF : 0x7F));
          rom_bank_ = bank ? bank : 1;
          break;
        }
        case 2: ram_bank_ = value; break;
        default:  // latch: 0 then 1
          if (has_rtc_ && latch_last_ == 0x00 && value == 0x01) {
            latched_ = rtc_;
            write_footer();
          }
          latch_last_ = value;
          break;
      }
      return;
    case Mbc::Mbc5:
      if (addr < 0x2000) ram_enable_ = value == 0x0A;  // (MBC5: the whole byte)
      else if (addr < 0x3000) rom_bank_ = u16((rom_bank_ & 0x100) | value);
      else if (addr < 0x4000) rom_bank_ = u16((rom_bank_ & 0xFF) | (value & 1) << 8);
      else if (addr < 0x6000) ram_bank_ = u8(value & 0x0F);
      return;
  }
}

size_t Cartridge::ram_bank_offset() const {
  if (ram_size_ == 0) return 0;
  size_t bank = 0;
  switch (mbc_) {
    case Mbc::None: case Mbc::Mbc2: break;
    case Mbc::Mbc1: bank = mode_ ? ram_bank_ : 0; break;
    case Mbc::Mbc3:
      if (ram_bank_ > (mbc30_ ? 7 : 3)) return ram_size_;
      bank = ram_bank_;
      break;
    case Mbc::Mbc5: bank = rumble_ ? (ram_bank_ & 0x07) : ram_bank_; break;
  }
  return (bank * 0x2000) % ram_size_;
}

u8 Cartridge::read_ram(u16 addr) const {
  if (!ram_enabled()) return 0xFF;
  switch (mbc_) {
    case Mbc::None:
      return ram_size_ == 0 ? 0xFF : ram_at(addr & 0x1FFF);
    case Mbc::Mbc1: {
      if (ram_size_ == 0) return 0xFF;
      const size_t bank = mode_ ? ram_bank_ : 0;
      return ram_at(bank * 0x2000 + (addr & 0x1FFF));
    }
    case Mbc::Mbc2:
      return u8(0xF0 | save_[addr & 0x1FF]);
    case Mbc::Mbc3:
      if (ram_bank_ >= 0x08 && ram_bank_ <= 0x0C) {
        if (!has_rtc_) return 0xFF;
        switch (ram_bank_) {
          case 0x08: return latched_.seconds;
          case 0x09: return latched_.minutes;
          case 0x0A: return latched_.hours;
          case 0x0B: return latched_.days_low;
          default: return latched_.days_high;
        }
      }
      if (ram_size_ == 0 || ram_bank_ > (mbc30_ ? 7 : 3)) return 0xFF;
      return ram_at(size_t(ram_bank_) * 0x2000 + (addr & 0x1FFF));
    case Mbc::Mbc5: {
      if (ram_size_ == 0) return 0xFF;
      const size_t bank = rumble_ ? (ram_bank_ & 0x07) : ram_bank_;
      return ram_at(bank * 0x2000 + (addr & 0x1FFF));
    }
  }
  return 0xFF;
}

void Cartridge::write_ram(u16 addr, u8 value) {
  if (!ram_enabled()) return;
  switch (mbc_) {
    case Mbc::None:
      if (ram_size_) ram_at(addr & 0x1FFF) = value;
      return;
    case Mbc::Mbc1: {
      if (ram_size_ == 0) return;
      const size_t bank = mode_ ? ram_bank_ : 0;
      ram_at(bank * 0x2000 + (addr & 0x1FFF)) = value;
      return;
    }
    case Mbc::Mbc2:
      save_[addr & 0x1FF] = u8(value & 0x0F);
      return;
    case Mbc::Mbc3:
      if (ram_bank_ >= 0x08 && ram_bank_ <= 0x0C) {
        if (!has_rtc_) return;
        switch (ram_bank_) {
          case 0x08: rtc_.seconds = u8(value & 0x3F); rtc_cycles_ = 0; break;  // (restarts the second)
          case 0x09: rtc_.minutes = u8(value & 0x3F); break;
          case 0x0A: rtc_.hours = u8(value & 0x1F); break;
          case 0x0B: rtc_.days_low = value; break;
          default: rtc_.days_high = u8(value & 0xC1); break;
        }
        latched_ = rtc_;
        write_footer();
        return;
      }
      if (ram_size_ == 0 || ram_bank_ > (mbc30_ ? 7 : 3)) return;
      ram_at(size_t(ram_bank_) * 0x2000 + (addr & 0x1FFF)) = value;
      return;
    case Mbc::Mbc5: {
      if (ram_size_ == 0) return;
      const size_t bank = rumble_ ? (ram_bank_ & 0x07) : ram_bank_;
      ram_at(bank * 0x2000 + (addr & 0x1FFF)) = value;
      return;
    }
  }
}

// One second: each register counts in its own bit width and only carries at
// its real limit, so a value set out of range (63 seconds) wraps to 0 without
// carrying, as on the chip.
void Cartridge::rtc_second() {
  rtc_cycles_ = 0;
  rtc_.seconds = u8((rtc_.seconds + 1) & 0x3F);
  if (rtc_.seconds != 60) return;
  rtc_.seconds = 0;
  write_footer();  // (once a minute)
  rtc_.minutes = u8((rtc_.minutes + 1) & 0x3F);
  if (rtc_.minutes != 60) return;
  rtc_.minutes = 0;
  rtc_.hours = u8((rtc_.hours + 1) & 0x1F);
  if (rtc_.hours != 24) return;
  rtc_.hours = 0;
  if (++rtc_.days_low != 0) return;
  if (rtc_.days_high & 1) rtc_.days_high = u8((rtc_.days_high & ~1) | 0x80);  // day 511 -> 0: carry
  else rtc_.days_high |= 1;
}

void Cartridge::rtc_advance(s64 seconds) {
  if (seconds <= 0 || (rtc_.days_high & 0x40)) return;
  // Whole minutes, hours and days at once when the registers are in range;
  // the remainder (and anything out of range) second by second.
  if (rtc_.seconds < 60 && rtc_.minutes < 60 && rtc_.hours < 24) {
    s64 total = rtc_.seconds + 60LL * rtc_.minutes + 3600LL * rtc_.hours +
                86400LL * (rtc_.days_low | (rtc_.days_high & 1) << 8) + seconds;
    s64 days = total / 86400;
    total %= 86400;
    if (days > 511) rtc_.days_high |= 0x80;
    days %= 512;
    rtc_.days_low = u8(days);
    rtc_.days_high = u8((rtc_.days_high & 0xC0) | (days >> 8));
    rtc_.hours = u8(total / 3600);
    rtc_.minutes = u8(total / 60 % 60);
    rtc_.seconds = u8(total % 60);
    return;
  }
  for (s64 i = 0; i < seconds && i < 86400 * 2; ++i) rtc_second();
}

void Cartridge::set_host_time(s64 now) {
  host_time_ = now;
  host_cycles_ = 0;
  if (has_rtc_) write_footer();
}

void Cartridge::write_footer() {
  if (!has_rtc_) return;
  std::vector<u8> f;
  for (const Rtc* r : {&rtc_, &latched_}) {
    put32(f, r->seconds);
    put32(f, r->minutes);
    put32(f, r->hours);
    put32(f, r->days_low);
    put32(f, r->days_high);
  }
  for (int i = 0; i < 8; ++i) f.push_back(u8(u64(host_time_) >> (8 * i)));
  std::copy(f.begin(), f.end(), save_.begin() + std::ptrdiff_t(ram_size_));
  std::copy(f.begin(), f.end(), footer_shadow_.begin());
}

void Cartridge::sync_save() {
  if (mbc_ == Mbc::Mbc2)
    for (size_t i = 0; i < 512; ++i) save_[i] &= 0x0F;  // (4-bit RAM: a loaded file may have more)
  if (!has_rtc_) return;
  const u8* p = save_.data() + ram_size_;
  if (std::equal(footer_shadow_.begin(), footer_shadow_.end(), p)) return;
  // A file written by the frontend (or another emulator): the clock as it was
  // then, moved on by the time since. (VBA-M's older 44-byte footer has a
  // 32-bit time; a file that short leaves its last 4 bytes as they were.)
  auto reg = [&](int i) { return u8(get_le(p + 4 * i, 4)); };
  rtc_ = {u8(reg(0) & 0x3F), u8(reg(1) & 0x3F), u8(reg(2) & 0x1F), reg(3), u8(reg(4) & 0xC1)};
  latched_ = {u8(reg(5) & 0x3F), u8(reg(6) & 0x3F), u8(reg(7) & 0x1F), reg(8), u8(reg(9) & 0xC1)};
  const s64 saved = s64(get_le(p + 40, 8));
  rtc_cycles_ = 0;
  if (saved > 0) rtc_advance(host_time_ - saved);
  write_footer();
}

void Cartridge::serialize(Archive& ar) {
  // In place, and only the size this cartridge has: the frontend holds pointers into it.
  std::vector<u8> ram;
  if (ar.saving()) ram = save_;
  ar.io(ram);
  ar.require(ram.size() == save_.size());
  if (!ar.ok()) return;
  if (ar.loading()) std::copy(ram.begin(), ram.end(), save_.begin());
  ar.io(ram_enable_);
  ar.io(rom_bank_);
  ar.io(ram_bank_);
  ar.io(mode_);
  ar.io(latch_last_);
  ar.io(rtc_);
  ar.io(latched_);
  ar.io(rtc_cycles_);
  ar.io(host_time_);
  ar.io(host_cycles_);
  if (ar.loading()) std::copy(save_.begin() + std::ptrdiff_t(ram_size_), save_.end(), footer_shadow_.begin());
}

}  // namespace emu::gb
