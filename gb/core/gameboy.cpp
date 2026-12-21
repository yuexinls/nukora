// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "gb/core/gameboy.h"

#include <utility>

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

// The DMG's I/O registers as the boot ROM leaves them (Pan Docs, "Power Up
// Sequence"; mooneye's boot_hwio-dmgABCmgb). Bits that read as 1 come from
// kIoReadMask; these are what is stored.
constexpr std::pair<u8, u8> kPostBootIo[] = {
    {0x10, 0x80}, {0x11, 0xBF}, {0x12, 0xF3}, {0x14, 0xBF}, {0x16, 0x3F}, {0x19, 0xBF}, {0x1A, 0x7F},
    {0x1C, 0x9F}, {0x1E, 0xBF}, {0x23, 0xBF}, {0x24, 0x77}, {0x25, 0xF3}, {0x26, 0x81},
    {0x40, 0x91}, {0x47, 0xFC},
};

bool GameBoy::load(const std::vector<u8>& rom, std::string& error) {
  if (!cart_.load(rom, error)) return false;
  power_on();
  return true;
}

bool GameBoy::set_boot_rom(const std::vector<u8>& boot) {
  if (!boot.empty() && boot.size() != 256) {
    boot_rom_.clear();
    return false;
  }
  boot_rom_ = boot;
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
  p1_ = 0x30;
  sb_ = sc_ = serial_bits_ = 0;
  serial_out_.clear();
  cycles_ = 0;
  dma_reg_ = 0xFF;
  dma_delay_ = 0;
  dma_active_ = false;
  dma_index_ = 0;
  dma_value_ = 0xFF;
  rumble_cycles_ = 0;
  rumble_level_ = 0;
  dot_ = 0;
  ly_ = 0;
  boot_mapped_ = !boot_rom_.empty();
  if (boot_mapped_) {  // the real thing: everything at zero, from $0000
    if_ = 0;
    timer_.reset(0);
    return;
  }
  // The DMG boot ROM's hand-over state (DMG-CPU A/B/C).
  if_ = 0x01;  // (V-blank requested)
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
  timer_.reset(0xABC8);
  p1_ = 0x00;  // (the boot ROM leaves both groups selected: P1 reads $CF)
  for (auto [reg, value] : kPostBootIo) io_[reg] = value;
}

void GameBoy::set_buttons(u8 pressed) {
  const u8 before = joypad_lines();
  buttons_ = pressed;
  update_joypad(before);
}

u8 GameBoy::joypad_lines() const {
  u8 lines = 0x0F;
  if (!(p1_ & 0x10)) lines &= u8(~buttons_ & 0x0F);         // directions
  if (!(p1_ & 0x20)) lines &= u8(~(buttons_ >> 4) & 0x0F);  // A B Select Start
  return lines;
}

// A line going low (a press, or selecting a group with a button held) raises
// the joypad interrupt and wakes the CPU from STOP.
void GameBoy::update_joypad(u8 before) {
  const u8 now = joypad_lines();
  if (before & ~now & 0x0F) {
    if_ |= Joypad;
    if (cpu_.stopped()) cpu_.leave_stop();
  }
}

void GameBoy::run_frame() {
  rumble_cycles_ = 0;
  run_cycles(kCyclesPerFrame);
  rumble_level_ = float(rumble_cycles_) / float(kCyclesPerFrame);
}

void GameBoy::run_cycles(u64 m_cycles) {
  const u64 end = cycles_ + m_cycles;
  while (cycles_ < end) cpu_.step();
}

void GameBoy::tick() {
  ++cycles_;
  cart_.tick_rtc();
  if (cart_.rumble_motor()) ++rumble_cycles_;
  // OAM DMA: this cycle's byte, then a requested (re)start takes over.
  if (dma_active_) {
    dma_value_ = dma_source_read(u16(dma_src_ + dma_index_));
    oam_[dma_index_] = dma_value_;
    if (++dma_index_ == 160) dma_active_ = false;
  }
  if (dma_delay_ && --dma_delay_ == 0) {
    dma_active_ = true;
    dma_src_ = dma_next_src_;
    dma_index_ = 0;
  }
  // Serial, internal clock: one bit every 512 clocks (8192 Hz), shifted one
  // M-cycle before counter bit 8 falls. (mooneye's boot_sclk_align, boot_div
  // and div_timing together allow only this: DIV is read after the cycle's
  // count, the hand-over counter is $ABC8, and the shift leads bit 8 by 4.)
  const bool serial_clock_before = ((timer_.counter() + 4) >> 8) & 1;
  if (timer_.tick()) if_ |= TimerIrq;
  if ((sc_ & 0x81) == 0x81 && serial_clock_before && !(((timer_.counter() + 4) >> 8) & 1)) {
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

int GameBoy::bus_of(u16 addr) {
  if (addr < 0x8000 || (addr >= 0xA000 && addr < 0xFE00)) return 1;
  if (addr < 0xA000) return 2;
  return 0;
}

u8 GameBoy::dma_source_read(u16 addr) {
  if (addr >= 0xE000) addr = u16(addr - 0x2000);  // ($E000-$FFFF: the WRAM behind the echo)
  if (addr < 0x8000) return cart_.read_rom(addr);
  if (addr < 0xA000) return vram_[addr & 0x1FFF];
  if (addr < 0xC000) return cart_.read_ram(addr);
  return wram_[addr & 0x1FFF];
}

u8 GameBoy::read(u16 addr) {
  tick();
  if (dma_active_) {
    if (addr >= 0xFE00 && addr < 0xFF00) return 0xFF;  // OAM is the DMA's
    const int bus = bus_of(addr);
    if (bus && bus == bus_of(dma_src_ >= 0xE000 ? u16(dma_src_ - 0x2000) : dma_src_)) return dma_value_;
  }
  return peek(addr);
}

void GameBoy::write(u16 addr, u8 value) {
  tick();
  if (dma_active_) {
    if (addr >= 0xFE00 && addr < 0xFF00) return;
    const int bus = bus_of(addr);
    if (bus && bus == bus_of(dma_src_ >= 0xE000 ? u16(dma_src_ - 0x2000) : dma_src_)) return;
  }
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

// DMG STOP: the CPU (and the screen, on hardware) sleeps until a button press
// on a selected line; with one already held it does not sleep at all.
void GameBoy::stop() {
  timer_.write(0xFF04, 0);  // (STOP clears DIV)
  if (joypad_lines() != 0x0F) cpu_.leave_stop();
}

u8 GameBoy::peek(u16 addr) {
  if (addr < 0x100 && boot_mapped_) return boot_rom_[addr];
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
    case 0xFF00: return u8(0xC0 | p1_ | joypad_lines());
    case 0xFF01: return sb_;
    case 0xFF02: return u8(sc_ | 0x7E);
    case 0xFF04: case 0xFF05: case 0xFF06: case 0xFF07: return timer_.read(addr);
    case 0xFF0F: return u8(if_ | 0xE0);
    case 0xFF41: {  // STAT (coarse until M30)
      const u8 mode = !(io_[0x40] & 0x80) ? 0 : ly_ >= 144 ? 1 : dot_ < 80 ? 2 : dot_ < 252 ? 3 : 0;
      return u8(0x80 | (io_[0x41] & 0x78) | (ly_ == io_[0x45] ? 0x04 : 0) | mode);
    }
    case 0xFF44: return ly_;
    case 0xFF46: return dma_reg_;
    default: return u8(io_[addr & 0x7F] | kIoReadMask[addr & 0x7F]);
  }
}

void GameBoy::write_io(u16 addr, u8 value) {
  switch (addr) {
    case 0xFF00: {
      const u8 before = joypad_lines();
      p1_ = u8(value & 0x30);
      update_joypad(before);
      break;
    }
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
    case 0xFF46:
      dma_reg_ = value;
      dma_next_src_ = u16(value << 8);
      dma_delay_ = 2;
      break;
    case 0xFF50:
      if (value & 1) boot_mapped_ = false;  // the boot ROM is gone until power-off
      break;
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
  ar.io(boot_mapped_);
  ar.io(buttons_);
  ar.io(dma_reg_);
  ar.io(dma_delay_);
  ar.io(dma_next_src_);
  ar.io(dma_active_);
  ar.io(dma_index_);
  ar.io(dma_src_);
  ar.io(dma_value_);
  ar.io(dot_);
  ar.io(ly_);
  ar.io(cycles_);
}

}  // namespace emu::gb
