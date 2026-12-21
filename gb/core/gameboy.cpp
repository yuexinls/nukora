// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "gb/core/gameboy.h"

namespace emu::gb {

namespace {
// $FF00-$FF7F on the DMG: the bits that always read 1. $FF means the register
// does not exist (reads $FF, writes ignored), as do the CGB's.
constexpr u8 kIoReadMask[0x80] = {
    // FF00: P1 SB SC -- DIV TIMA TMA TAC, then unused, then IF
    0xC0, 0x00, 0x7E, 0xFF, 0x00, 0x00, 0x00, 0xF8, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xE0,
    // FF10: sound channels 1-2
    0x80, 0x3F, 0x00, 0xFF, 0xBF, 0xFF, 0x3F, 0x00, 0xFF, 0xBF, 0x7F, 0xFF, 0x9F, 0xFF, 0xBF, 0xFF,
    // FF20: channel 4, master control, unused
    0xFF, 0x00, 0x00, 0xBF, 0x00, 0x00, 0x70, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    // FF30: wave RAM
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    // FF40: LCDC STAT SCY SCX LY LYC DMA BGP OBP0 OBP1 WY WX, then the CGB's
    0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
};
}  // namespace

bool GameBoy::load(const std::vector<u8>& rom, std::string& error) {
  if (!cart_.load(rom, error)) return false;
  power_on();
  return true;
}

void GameBoy::power_on() {
  cart_.reset();
  cpu_.reset();
  vram_.fill(0);
  wram_.fill(0);
  oam_.fill(0);
  hram_.fill(0);
  io_.fill(0);
  ie_ = 0;
  if_ = 0x01;  // (the boot ROM leaves V-blank requested)
  p1_ = 0x30;
  sb_ = sc_ = serial_bits_ = 0;
  serial_out_.clear();
  cycles_ = 0;
  // The DMG boot ROM's hand-over state (DMG-CPU B/C).
  auto& r = cpu_.regs();
  r.a = 0x01;
  r.f = 0xB0;
  r.b = 0x00;
  r.c = 0x13;
  r.d = 0x00;
  r.e = 0xD8;
  r.h = 0x01;
  r.l = 0x4D;
  r.sp = 0xFFFE;
  r.pc = 0x0100;
  timer_.reset(0xABCC);
  io_[0x40] = 0x91;  // LCDC: on
  io_[0x47] = 0xFC;  // BGP
  dot_ = 0;
  ly_ = 0;
}

void GameBoy::run_frame() { run_cycles(kCyclesPerFrame); }

void GameBoy::run_cycles(u64 m_cycles) {
  const u64 end = cycles_ + m_cycles;
  while (cycles_ < end) cpu_.step();
}

void GameBoy::tick() {
  ++cycles_;
  const bool serial_clock_before = (timer_.counter() >> 8) & 1;
  if (timer_.tick()) if_ |= TimerIrq;
  // Serial, internal clock: one bit per falling edge of counter bit 8 (8192 Hz).
  if ((sc_ & 0x81) == 0x81 && serial_clock_before && !((timer_.counter() >> 8) & 1)) {
    sb_ = u8(sb_ << 1 | 1);  // (nothing connected: the line reads high)
    if (++serial_bits_ == 8) {
      serial_bits_ = 0;
      sc_ &= 0x7F;
      if_ |= Serial;
    }
  }
  // The line counter (M30: the PPU).
  if (io_[0x40] & 0x80) {
    dot_ = u16(dot_ + 4);
    if (dot_ >= 456) {
      dot_ = u16(dot_ - 456);
      if (++ly_ == 144) if_ |= VBlank;
      if (ly_ == 154) ly_ = 0;
    }
  } else {
    dot_ = 0;
    ly_ = 0;
  }
}

u8 GameBoy::read(u16 addr) {
  tick();
  return peek(addr);
}

void GameBoy::write(u16 addr, u8 value) {
  tick();
  if (addr < 0x8000) cart_.write_rom(addr, value);
  else if (addr < 0xA000) vram_[addr & 0x1FFF] = value;
  else if (addr < 0xC000) cart_.write_ram(addr, value);
  else if (addr < 0xFE00) wram_[addr & 0x1FFF] = value;  // (and the echo at $E000-$FDFF)
  else if (addr < 0xFEA0) oam_[addr - 0xFE00] = value;
  else if (addr < 0xFF00) {}  // unusable
  else if (addr < 0xFF80) write_io(addr, value);
  else if (addr < 0xFFFF) hram_[addr - 0xFF80] = value;
  else ie_ = value;
}

void GameBoy::idle(u16) { tick(); }

u8 GameBoy::peek(u16 addr) {
  if (addr < 0x8000) return cart_.read_rom(addr);
  if (addr < 0xA000) return vram_[addr & 0x1FFF];
  if (addr < 0xC000) return cart_.read_ram(addr);
  if (addr < 0xFE00) return wram_[addr & 0x1FFF];
  if (addr < 0xFEA0) return oam_[addr - 0xFE00];
  if (addr < 0xFF00) return 0x00;  // unusable (DMG)
  if (addr < 0xFF80) return read_io(addr);
  if (addr < 0xFFFF) return hram_[addr - 0xFF80];
  return ie_;
}

u8 GameBoy::read_io(u16 addr) {
  switch (addr) {
    case 0xFF00: return u8(0xC0 | p1_ | 0x0F);  // (no buttons yet)
    case 0xFF01: return sb_;
    case 0xFF02: return u8(sc_ | 0x7E);
    case 0xFF04: case 0xFF05: case 0xFF06: case 0xFF07: return timer_.read(addr);
    case 0xFF0F: return u8(if_ | 0xE0);
    case 0xFF41: {  // STAT (coarse until M30)
      const u8 mode = !(io_[0x40] & 0x80) ? 0 : ly_ >= 144 ? 1 : dot_ < 80 ? 2 : dot_ < 252 ? 3 : 0;
      return u8(0x80 | (io_[0x41] & 0x78) | (ly_ == io_[0x45] ? 0x04 : 0) | mode);
    }
    case 0xFF44: return ly_;
    default: return u8(io_[addr & 0x7F] | kIoReadMask[addr & 0x7F]);
  }
}

void GameBoy::write_io(u16 addr, u8 value) {
  switch (addr) {
    case 0xFF00: p1_ = u8(value & 0x30); break;
    case 0xFF01: sb_ = value; break;
    case 0xFF02:
      sc_ = u8(value & 0x81);
      if ((value & 0x81) == 0x81) {  // a transfer starts on our clock
        serial_bits_ = 0;
        serial_out_ += char(sb_);
      }
      break;
    case 0xFF04: case 0xFF05: case 0xFF06: case 0xFF07: timer_.write(addr, value); break;
    case 0xFF0F: if_ = u8(value & 0x1F); break;
    case 0xFF44: break;  // LY: read-only
    default:
      if (kIoReadMask[addr & 0x7F] != 0xFF) io_[addr & 0x7F] = value;
      break;
  }
}

void GameBoy::serialize(Archive& ar) {
  cart_.serialize(ar);
  cpu_.serialize(ar);
  timer_.serialize(ar);
  ar.io(vram_);
  ar.io(wram_);
  ar.io(oam_);
  ar.io(hram_);
  ar.io(io_);
  ar.io(ie_);
  ar.io(if_);
  ar.io(p1_);
  ar.io(sb_);
  ar.io(sc_);
  ar.io(serial_bits_);
  ar.io(dot_);
  ar.io(ly_);
  ar.io(cycles_);
}

}  // namespace emu::gb
