// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "gb/core/gameboy.h"

#include <bit>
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
// The divider's count when the CGB boot ROM hands over (mooneye boot_div-cgbABCDE).
constexpr u16 kCgbBootCounter = 0x2674;

// ... and when the Super Game Boy's does. It first sends the header ($0104-
// $0157) to the SNES in 6 packets of 14 bytes with a checksum each, and a 1 is
// sent an M-cycle faster than a 0, so the count depends on the cartridge
// (worked out from mooneye's boot_div-S and boot_div2-S, which each allow one value).
u16 sgb_boot_counter(const std::vector<u8>& rom) {
  int ones = 0;
  for (size_t packet = 0; packet < 6; ++packet) {
    u8 sum = 0;
    for (size_t i = 0x104 + packet * 14; i < 0x104 + (packet + 1) * 14; ++i) {
      const u8 b = i < rom.size() ? rom[i] : u8(0xFF);
      ones += std::popcount(b);
      sum = u8(sum + b);
    }
    ones += std::popcount(sum);
  }
  return u16(0xDCDC - 4 * ones);
}
}  // namespace

bool GameBoy::load(const std::vector<u8>& rom, std::string& error) {
  if (model_ != Model::Cgb && rom.size() > 0x143 && rom[0x143] == 0xC0) {
    error = "this game needs a Game Boy Color";
    return false;
  }
  if (!cart_.load(rom, error)) return false;
  power_on();
  return true;
}

bool GameBoy::set_boot_rom(const std::vector<u8>& boot) {
  if (!boot.empty() && boot.size() != 256 && boot.size() != 0x900) {
    boot_rom_.clear();
    return false;
  }
  boot_rom_ = boot;
  return true;
}

void GameBoy::power_on() {
  cart_.reset();
  cpu_.reset();
  wram_.fill(0);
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
  const bool cgb = model_ == Model::Cgb;
  double_speed_ = false;
  key0_ = key1_ = 0;
  svbk_ = 0;
  speed_switch_wait_ = 0;
  hdma_src_ = hdma_dst_ = 0;
  hdma_blocks_ = 0x7F;
  hdma_active_ = false;
  hdma_done_ = true;
  ff72_ = ff73_ = ff74_ = rp_ = 0;
  ff75_ = 0;
  half_ = false;
  // A boot ROM that fits the model; a CGB one runs in CGB mode until it hands over.
  boot_mapped_ = !boot_rom_.empty() && (!is_sgb() || icd_) && (boot_rom_.size() == 0x900) == cgb;
  ppu_.set_cgb(cgb, cgb && (boot_mapped_ || cart_.cgb_flag()));
  ppu_.reset(!boot_mapped_);
  apu_.set_cgb(cgb);
  const std::vector<u8>& image = cart_.rom();
  sgb_.reset(is_sgb() && image.size() > 0x14B && image[0x146] == 0x03 && image[0x14B] == 0x33);
  apu_.reset();
  if (boot_mapped_) {  // the real thing: everything at zero, from $0000
    if_ = 0;
    timer_.reset(0);
    return;
  }
  if (cgb) {
    // The CGB boot ROM's hand-over (CPU CGB A-E): to a Color game, or to a
    // DMG game in compatibility mode (mooneye boot_regs-cgb, boot_hwio-C).
    // Without the boot ROM there is no title table to colourise by, so a DMG
    // game gets the boot ROM's palettes for a game it does not know.
    if_ = 0x01;
    auto& r = cpu_.regs();
    r.a = 0x11;
    r.f = 0x80;
    r.c = 0x00;
    r.h = 0x00;
    r.sp = 0xFFFE;
    r.pc = 0x0100;
    if (cart_.cgb_flag()) {
      r.b = 0x00;
      r.d = 0xFF, r.e = 0x56, r.l = 0x0D;
    } else {
      // B: the title's checksum when the licensee is Nintendo (what the boot
      // ROM looked the palette up by), else 0.
      const std::vector<u8>& rom = cart_.rom();
      const bool nintendo = rom.size() > 0x150 &&
                            (rom[0x14B] == 0x01 || (rom[0x14B] == 0x33 && rom[0x144] == '0' && rom[0x145] == '1'));
      u8 sum = 0;
      if (nintendo)
        for (int i = 0x134; i < 0x144; ++i) sum = u8(sum + rom[i]);
      r.b = sum;
      r.d = 0x00, r.e = 0x08, r.l = 0x7C;
      key0_ = 0x04;
      // The palettes the boot ROM gives a game its table does not know
      // (white, green, blue, black; sprites white, pink, brown, black).
      static const u16 kBg[4] = {0x7FFF, 0x1BEF, 0x6180, 0x0000};
      static const u16 kObj[4] = {0x7FFF, 0x421F, 0x1CF2, 0x0000};
      ppu_.compat_palettes(kBg, kObj, kObj);
    }
    timer_.reset(kCgbBootCounter);
    p1_ = 0x30;
    apu_.post_boot();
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
  if (is_sgb()) {
    // The Super Game Boy's own boot ROM: it sends the cartridge's header to the
    // SNES instead of showing a logo (mooneye boot_regs-sgb/-sgb2, boot_hwio-S).
    r.a = model_ == Model::Sgb2 ? 0xFF : 0x01;
    r.f = 0x00;
    r.c = 0x14;
    r.e = 0x00;
    r.h = 0xC0;
    r.l = 0x60;
    timer_.reset(sgb_boot_counter(image));
    p1_ = 0x30;
    apu_.post_boot();
    apu_.silence_boot_sound();
    return;
  }
  boot_vram();
  p1_ = 0x00;  // (the boot ROM leaves both groups selected: P1 reads $CF)
  apu_.post_boot();
}

// What the DMG boot ROM leaves in video RAM: the logo from the cartridge's
// header ($0104-$0133), each nibble's 4 pixels doubled to 8 and written to two
// rows (tiles 1-24 from $8010), the (R) tile (25), and the tile map that shows
// them ($9904-$990F, $9910, $9924-$992F). Some test ROMs draw with them.
void GameBoy::boot_vram() {
  u8* vram = ppu_.vram();
  int at = 0x0010;
  for (int i = 0; i < 48; ++i) {
    const u8 b = cart_.read_rom(u16(0x104 + i));
    for (int half = 0; half < 2; ++half) {
      const u8 nibble = u8(half ? (b & 0x0F) : (b >> 4));
      u8 doubled = 0;
      for (int bit = 0; bit < 4; ++bit)
        if (nibble & (1 << bit)) doubled |= u8(3 << (bit * 2));
      vram[at] = doubled;
      vram[at + 2] = doubled;
      at += 4;
    }
  }
  static constexpr u8 kRegistered[8] = {0x3C, 0x42, 0xB9, 0xA5, 0xB9, 0xA5, 0x42, 0x3C};
  for (int i = 0; i < 8; ++i) vram[0x0190 + i * 2] = kRegistered[i];
  vram[0x1910] = 0x19;
  for (int i = 0; i < 12; ++i) {
    vram[0x1904 + i] = u8(1 + i);
    vram[0x1924 + i] = u8(13 + i);
  }
}

void GameBoy::set_buttons(int player, u8 pressed) {
  const u8 before = joypad_lines();
  buttons_[size_t(player & 3)] = pressed;
  update_joypad(before);
}

u8 GameBoy::joypad_lines() const {
  if (icd_) return icd_->read_p1(p1_);
  if (is_sgb() && p1_ == 0x30) return sgb_.id_lines();
  const u8 held = buttons_[size_t(is_sgb() ? sgb_.player() : 0)];
  u8 lines = 0x0F;
  if (!(p1_ & 0x10)) lines &= u8(~held & 0x0F);         // directions
  if (!(p1_ & 0x20)) lines &= u8(~(held >> 4) & 0x0F);  // A B Select Start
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
  const u64 begin = cycles_, frames = ppu_.frames();
  while (ppu_.frames() == frames) {
    cpu_.step();
    // (with the LCD off, a frame's time; in double speed a frame takes twice the M-cycles)
    const u64 spent = (cycles_ - begin) >> (double_speed_ ? 1 : 0);
    if ((!ppu_.lcd_on() && spent >= kCyclesPerFrame) || spent >= 2 * kCyclesPerFrame) break;
  }
  if (is_sgb() && !icd_) sgb_.frame(ppu_.frame(), ppu_.lcd_on());
  rumble_level_ = float(rumble_cycles_) / float(cycles_ - begin);
}

void GameBoy::run_cycles(u64 m_cycles) {
  const u64 end = cycles_ + m_cycles;
  while (cycles_ < end) cpu_.step();
}

void GameBoy::tick() {
  tick_hardware();
  // H-blank DMA: 16 bytes as each visible line's drawing ends.
  if (ppu_.take_hblank()) {
    if (hdma_active_) hdma_block();
    if (icd_) icd_->lcd_line(ppu_.line(), ppu_.line_pixels());
  }
}

void GameBoy::tick_hardware() {
  ++cycles_;
  // In double speed every other M-cycle is a real-time one (4 clocks of the
  // 4 MHz clock) for what keeps real time.
  half_ = !half_;
  const bool real_time = !double_speed_ || half_;
  if (speed_switch_wait_ && --speed_switch_wait_ == 0) cpu_.leave_stop();
  if (real_time) cart_.tick_rtc();
  if (cart_.rumble_motor()) ++rumble_cycles_;
  // OAM DMA: this cycle's byte, then a requested (re)start takes over.
  if (dma_active_) {
    dma_value_ = dma_source_read(u16(dma_src_ + dma_index_));
    ppu_.oam()[dma_index_] = dma_value_;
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
  const int apu_bit = double_speed_ ? 13 : 12;  // DIV bit 4 (bit 5 in double speed)
  const bool apu_clock_before = (timer_.counter() >> apu_bit) & 1;
  if (timer_.tick()) if_ |= TimerIrq;
  if (apu_clock_before && !((timer_.counter() >> apu_bit) & 1)) apu_.frame_sequencer_step();
  if (real_time) apu_.tick();
  if ((sc_ & 0x81) == 0x81 && serial_clock_before && !(((timer_.counter() + 4) >> 8) & 1)) {
    sb_ = u8(sb_ << 1 | 1);  // (nothing connected: the line reads high)
    if (++serial_bits_ == 8) {
      serial_bits_ = 0;
      sc_ &= 0x7F;
      if_ |= Serial;
    }
  }
  if_ |= ppu_.tick(double_speed_ ? 2 : 4);
}

// 16 bytes from the source to VRAM; the CPU waits 8 M-cycles (16 in double
// speed) while the rest of the console runs on.
void GameBoy::hdma_block() {
  for (int i = 0; i < 16; ++i) {
    ppu_.hdma_write(u16(0x8000 | (hdma_dst_ & 0x1FFF)), dma_source_read(hdma_src_));
    hdma_src_ = u16(hdma_src_ + 1);
    hdma_dst_ = u16(((hdma_dst_ + 1) & 0x1FFF));
  }
  for (int i = 0; i < (double_speed_ ? 16 : 8); ++i) tick_hardware();
  if (hdma_blocks_-- == 0) {
    hdma_blocks_ = 0x7F;
    hdma_active_ = false;
    hdma_done_ = true;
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
  if (addr < 0xA000) return ppu_.vram_at(addr);
  if (addr < 0xC000) return cart_.read_ram(addr);
  return wram_read(addr);
}

u8 GameBoy::read(u16 addr) {
  tick();
  if (dma_active_) {
    if (addr >= 0xFE00 && addr < 0xFF00) return 0xFF;  // OAM is the DMA's
    const int bus = bus_of(addr);
    if (bus && bus == bus_of(dma_src_ >= 0xE000 ? u16(dma_src_ - 0x2000) : dma_src_)) return dma_value_;
  }
  const u8 value = peek(addr);
  if (!patches_.empty() && addr < 0x8000 && !boot_mapped_)
    for (const Console::ReadPatch& p : patches_)
      if (p.address == addr && (p.compare < 0 || p.compare == value)) return p.value;
  return value;
}

void GameBoy::write(u16 addr, u8 value) {
  tick();
  if (dma_active_) {
    if (addr >= 0xFE00 && addr < 0xFF00) return;
    const int bus = bus_of(addr);
    if (bus && bus == bus_of(dma_src_ >= 0xE000 ? u16(dma_src_ - 0x2000) : dma_src_)) return;
  }
  if (addr < 0x8000) cart_.write_rom(addr, value);
  else if (addr < 0xA000) ppu_.cpu_write_vram(addr, value);
  else if (addr < 0xC000) cart_.write_ram(addr, value);
  else if (addr < 0xFE00) wram_[wram_index(addr)] = value;  // (and the echo at $E000-$FDFF)
  else if (addr < 0xFEA0) ppu_.cpu_write_oam(u16(addr - 0xFE00), value);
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
  if (model_ == Model::Cgb && (key1_ & 1)) {
    // The CGB's speed switch: the CPU stops for 2050 M-cycles.
    double_speed_ = !double_speed_;
    key1_ = 0;
    speed_switch_wait_ = 2050;
    return;
  }
  if (joypad_lines() != 0x0F) cpu_.leave_stop();
}

u8 GameBoy::peek(u16 addr) {
  if (boot_mapped_ && (addr < 0x100 || (boot_rom_.size() == 0x900 && addr >= 0x200 && addr < 0x900)))
    return boot_rom_[addr];
  if (addr < 0x8000) return cart_.read_rom(addr);
  if (addr < 0xA000) return ppu_.cpu_read_vram(addr);
  if (addr < 0xC000) return cart_.read_ram(addr);
  if (addr < 0xFE00) return wram_read(addr);
  if (addr < 0xFEA0) return ppu_.cpu_read_oam(u16(addr - 0xFE00));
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
    case 0xFF40: case 0xFF41: case 0xFF42: case 0xFF43: case 0xFF44: case 0xFF45:
    case 0xFF47: case 0xFF48: case 0xFF49: case 0xFF4A: case 0xFF4B:
      return ppu_.read(addr);
    case 0xFF46: return dma_reg_;
    case 0xFF4F: case 0xFF68: case 0xFF69: case 0xFF6A: case 0xFF6B: case 0xFF6C:
      return ppu_.read(addr);
    default:
      if (model_ == Model::Cgb) {
        switch (addr) {
          case 0xFF4C: return 0xFF;
          case 0xFF4D: return cgb_mode() ? u8(0x7E | (double_speed_ ? 0x80 : 0) | (key1_ & 1)) : 0xFF;
          case 0xFF55: return hdma_done_ ? u8(0xFF) : u8((hdma_active_ ? 0 : 0x80) | hdma_blocks_);
          case 0xFF56: return cgb_mode() ? u8(0x3C | (rp_ & 0xC1) | 0x02) : 0xFF;  // (no infrared received)
          case 0xFF70: return cgb_mode() ? u8(0xF8 | svbk_) : 0xFF;
          case 0xFF72: return ff72_;
          case 0xFF73: return ff73_;
          case 0xFF74: return cgb_mode() ? ff74_ : 0xFF;
          case 0xFF75: return u8(0x8F | ff75_);
          case 0xFF76: case 0xFF77: return apu_.read(addr);
          default: break;
        }
      }
      if (addr >= 0xFF10 && addr < 0xFF40) return apu_.read(addr);
      return u8(io_[addr & 0x7F] | kIoReadMask[addr & 0x7F]);
  }
}

void GameBoy::write_io(u16 addr, u8 value) {
  switch (addr) {
    case 0xFF00: {
      const u8 before = joypad_lines();
      p1_ = u8(value & 0x30);
      if (icd_) icd_->write_p1(p1_);
      else if (is_sgb()) sgb_.write(p1_);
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
    case 0xFF04: {  // (a DIV write that makes bit 4 fall steps the sound's frame sequencer)
      const bool before = (timer_.counter() >> 12) & 1;
      timer_.write(addr, value);
      if (before) apu_.frame_sequencer_step();
      break;
    }
    case 0xFF05: case 0xFF06: case 0xFF07: timer_.write(addr, value); break;
    case 0xFF0F: if_ = u8(value & 0x1F); break;
    case 0xFF40: case 0xFF41: case 0xFF42: case 0xFF43: case 0xFF44: case 0xFF45:
    case 0xFF47: case 0xFF48: case 0xFF49: case 0xFF4A: case 0xFF4B:
      if_ |= ppu_.write(addr, value);
      break;
    case 0xFF10: case 0xFF11: case 0xFF12: case 0xFF13: case 0xFF14: case 0xFF15: case 0xFF16: case 0xFF17:
    case 0xFF18: case 0xFF19: case 0xFF1A: case 0xFF1B: case 0xFF1C: case 0xFF1D: case 0xFF1E: case 0xFF1F:
    case 0xFF20: case 0xFF21: case 0xFF22: case 0xFF23: case 0xFF24: case 0xFF25: case 0xFF26: case 0xFF27:
    case 0xFF28: case 0xFF29: case 0xFF2A: case 0xFF2B: case 0xFF2C: case 0xFF2D: case 0xFF2E: case 0xFF2F:
    case 0xFF30: case 0xFF31: case 0xFF32: case 0xFF33: case 0xFF34: case 0xFF35: case 0xFF36: case 0xFF37:
    case 0xFF38: case 0xFF39: case 0xFF3A: case 0xFF3B: case 0xFF3C: case 0xFF3D: case 0xFF3E: case 0xFF3F:
      apu_.write(addr, value);
      break;
    case 0xFF46:
      dma_reg_ = value;
      dma_next_src_ = u16(value << 8);
      dma_delay_ = 2;
      break;
    case 0xFF50:
      if ((value & 1) && boot_mapped_) {  // the boot ROM is gone until power-off
        boot_mapped_ = false;
        if (model_ == Model::Cgb) ppu_.set_cgb_mode(!(key0_ & 0x04));  // (KEY0: a DMG game's compatibility mode)
      }
      break;
    case 0xFF4C:
      if (model_ == Model::Cgb && boot_mapped_) key0_ = value;
      break;
    case 0xFF4D:
      if (cgb_mode()) key1_ = value & 1;
      break;
    case 0xFF4F: case 0xFF68: case 0xFF69: case 0xFF6A: case 0xFF6B: case 0xFF6C:
      ppu_.write(addr, value);
      break;
    case 0xFF51: hdma_src_ = u16((value << 8) | (hdma_src_ & 0xF0)); break;
    case 0xFF52: hdma_src_ = u16((hdma_src_ & 0xFF00) | (value & 0xF0)); break;
    case 0xFF53: hdma_dst_ = u16(((value & 0x1F) << 8) | (hdma_dst_ & 0xF0)); break;
    case 0xFF54: hdma_dst_ = u16((hdma_dst_ & 0x1F00) | (value & 0xF0)); break;
    case 0xFF55:
      if (!cgb_mode()) break;
      if (hdma_active_ && !(value & 0x80)) {
        // Stops an H-blank DMA; the written length replaces the count (SameSuite
        // hdma_lcd_off / hdma_mode0: writing 0 then reads $80).
        hdma_active_ = false;
        hdma_blocks_ = value & 0x7F;
        break;
      }
      hdma_blocks_ = value & 0x7F;
      hdma_done_ = false;
      if (value & 0x80) {
        hdma_active_ = true;
        // With the LCD off, or started in H-blank, one block at once.
        if (!ppu_.lcd_on() || ppu_.in_hblank()) hdma_block();
      } else {
        // General DMA: everything now.
        while (!hdma_done_) hdma_block();
      }
      break;
    case 0xFF56:
      if (cgb_mode()) rp_ = value & 0xC1;
      break;
    case 0xFF70:
      if (cgb_mode()) svbk_ = value & 7;
      break;
    case 0xFF72: if (model_ == Model::Cgb) ff72_ = value; break;
    case 0xFF73: if (model_ == Model::Cgb) ff73_ = value; break;
    case 0xFF74: if (cgb_mode()) ff74_ = value; break;
    case 0xFF75: if (model_ == Model::Cgb) ff75_ = value & 0x70; break;
    default:
      if (kIoReadMask[addr & 0x7F] != 0xFF) io_[addr & 0x7F] = value;
      break;
  }
}

void GameBoy::serialize(Archive& ar) {
  cart_.serialize(ar);
  cpu_.serialize(ar);
  timer_.serialize(ar);
  ppu_.serialize(ar);
  apu_.serialize(ar);
  if (is_sgb()) {
    for (size_t p = 1; p < 4; ++p) ar.io(buttons_[p]);
    sgb_.serialize(ar);
  }
  ar.io(wram_);
  ar.io(hram_);
  ar.io(io_);
  ar.io(ie_);
  ar.io(if_);
  ar.io(p1_);
  ar.io(sb_);
  ar.io(sc_);
  ar.io(serial_bits_);
  ar.io(boot_mapped_);
  ar.io(double_speed_);
  ar.io(key0_);
  ar.io(key1_);
  ar.io(svbk_);
  ar.io(speed_switch_wait_);
  ar.io(hdma_src_);
  ar.io(hdma_dst_);
  ar.io(hdma_blocks_);
  ar.io(hdma_active_);
  ar.io(hdma_done_);
  ar.io(ff72_);
  ar.io(ff73_);
  ar.io(ff74_);
  ar.io(ff75_);
  ar.io(rp_);
  ar.io(half_);
  ar.io(buttons_[0]);
  ar.io(dma_reg_);
  ar.io(dma_delay_);
  ar.io(dma_next_src_);
  ar.io(dma_active_);
  ar.io(dma_index_);
  ar.io(dma_src_);
  ar.io(dma_value_);
  ar.io(cycles_);
  ar.require(svbk_ < 8 && hdma_blocks_ < 0x80 && (!dma_active_ || dma_index_ < 160));
}

}  // namespace emu::gb
