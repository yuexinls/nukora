// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// The Game Boy system's parts that no test ROM checks without a screen: the
// MBC3 clock (counting, latching, out-of-range values, the day carry, the
// battery file's footer and catch-up), the MBC5 rumble motor, the joypad
// (reading, its interrupt, waking from STOP), the boot ROM's hand-over,
// refused cartridge types, and save states (a state reloaded runs the same).
// The Game Boy Color's: WRAM and VRAM banks, general and H-blank DMA, the
// speed switch.
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "common/archive.h"
#include "common/tests/test_util.h"
#include "gb/core/gameboy.h"

using namespace emu;
using emu::gb::Cartridge;
using emu::gb::GameBoy;

namespace {

// A ROM of `banks` x 16 KiB with the header's type and RAM size, and `code`
// at $0100.
std::vector<u8> make_rom(u8 type, u8 ram_code, const std::vector<u8>& code, size_t banks = 2) {
  std::vector<u8> rom(banks * 0x4000, 0x00);
  std::memcpy(&rom[0x100], code.data(), code.size());
  std::memcpy(&rom[0x134], "NUKORA TEST", 11);
  rom[0x147] = type;
  rom[0x149] = ram_code;
  return rom;
}

constexpr u32 kSecond = 4194304 / 4;  // M-cycles

void select_rtc(Cartridge& c, u8 reg) {
  c.write_rom(0x0000, 0x0A);  // RAM/clock on
  c.write_rom(0x4000, reg);
}
u8 rtc_read(Cartridge& c, u8 reg) {
  select_rtc(c, reg);
  return c.read_ram(0xA000);
}
void latch(Cartridge& c) {
  c.write_rom(0x6000, 0);
  c.write_rom(0x6000, 1);
}
void tick_seconds(Cartridge& c, u32 seconds) {
  for (u64 i = 0; i < u64(seconds) * kSecond; ++i) c.tick_rtc();
}

void test_rtc() {
  Cartridge c;
  std::string error;
  CHECK(c.load(make_rom(0x10, 0x03, {0x18, 0xFE}), error));  // MBC3+TIMER+RAM+BATTERY
  CHECK(c.has_rtc() && c.has_battery());
  c.set_host_time(1'000'000);
  // Set 23:59:58, day 511.
  select_rtc(c, 0x08); c.write_ram(0xA000, 58);
  select_rtc(c, 0x09); c.write_ram(0xA000, 59);
  select_rtc(c, 0x0A); c.write_ram(0xA000, 23);
  select_rtc(c, 0x0B); c.write_ram(0xA000, 0xFF);
  select_rtc(c, 0x0C); c.write_ram(0xA000, 0x01);
  tick_seconds(c, 1);
  CHECK_EQ(rtc_read(c, 0x08), 58);  // not latched yet: the old copy
  latch(c);
  CHECK_EQ(rtc_read(c, 0x08), 59);
  tick_seconds(c, 1);
  latch(c);
  CHECK_EQ(rtc_read(c, 0x08), 0);
  CHECK_EQ(rtc_read(c, 0x09), 0);
  CHECK_EQ(rtc_read(c, 0x0A), 0);
  CHECK_EQ(rtc_read(c, 0x0B), 0);
  CHECK_EQ(rtc_read(c, 0x0C), 0x80);  // day 511 -> 0: the carry bit
  // Out of range: 63 seconds wraps to 0 without a minute.
  select_rtc(c, 0x08); c.write_ram(0xA000, 63);
  select_rtc(c, 0x09); c.write_ram(0xA000, 5);
  tick_seconds(c, 1);
  latch(c);
  CHECK_EQ(rtc_read(c, 0x08), 0);
  CHECK_EQ(rtc_read(c, 0x09), 5);
  // Halt stops it.
  select_rtc(c, 0x0C); c.write_ram(0xA000, 0x40);
  tick_seconds(c, 2);
  latch(c);
  CHECK_EQ(rtc_read(c, 0x08), 0);
  // The battery file: RAM + 48 bytes, the footer stamped with the host's time
  // (1,000,000 at power-on + the 5 emulated seconds since). A new console that
  // finds it a day and 90 s later moves the clock on by as much.
  select_rtc(c, 0x0C); c.write_ram(0xA000, 0x00);
  select_rtc(c, 0x08); c.write_ram(0xA000, 10);
  c.write_rom(0x4000, 0x00);
  c.write_ram(0xA123, 0x42);
  CHECK_EQ(c.save_size(), 32u * 1024 + 48);
  const std::vector<u8> file(c.save_data(), c.save_data() + c.save_size());
  u64 stamp = 0;
  for (int i = 0; i < 8; ++i) stamp |= u64(file[32 * 1024 + 40 + size_t(i)]) << (8 * i);
  CHECK_EQ(stamp, 1'000'005u);
  Cartridge d;
  CHECK(d.load(make_rom(0x10, 0x03, {0x18, 0xFE}), error));
  d.set_host_time(1'000'005 + 86400 + 90);
  std::copy(file.begin(), file.end(), d.save_data());  // (what the frontend does)
  d.sync_save();
  d.write_rom(0x0000, 0x0A);
  d.write_rom(0x4000, 0x00);
  CHECK_EQ(d.read_ram(0xA123), 0x42);
  latch(d);
  CHECK_EQ(rtc_read(d, 0x08), 40);  // 10 + 30
  CHECK_EQ(rtc_read(d, 0x09), 6);   // 5 + 1
  CHECK_EQ(rtc_read(d, 0x0B), 1);   // one day
  // Taken in once: syncing again changes nothing.
  d.sync_save();
  latch(d);
  CHECK_EQ(rtc_read(d, 0x08), 40);
}

void test_rumble_and_refusals() {
  GameBoy gb;
  std::string error;
  // Turn the motor on (RAM bank register bit 3), wait, off, loop.
  const std::vector<u8> code = {
      0x3E, 0x08, 0xEA, 0x00, 0x40,  // LD A,$08; LD ($4000),A
      0x18, 0xFE,                    // JR -2
  };
  CHECK(gb.load(make_rom(0x1C, 0x00, code), error));  // MBC5+RUMBLE
  CHECK(gb.cartridge().has_rumble());
  gb.run_frame();
  CHECK(gb.rumble() > 0.99f);
  CHECK(!gb.load(make_rom(0xFE, 0x00, code), error));
  CHECK(error.find("HuC3") != std::string::npos);
  CHECK(!gb.load(make_rom(0x0B, 0x00, code), error));
  CHECK(error.find("MMM01") != std::string::npos);
  CHECK(!gb.load(std::vector<u8>(0x1000, 0), error));
}

void test_joypad() {
  GameBoy gb;
  std::string error;
  // IE = joypad, select the buttons group (P1 = $10), then STOP; after STOP, read P1 into B and loop.
  const std::vector<u8> code = {
      0x3E, 0x10, 0xE0, 0xFF,  // LD A,$10; LDH (IE),A
      0xAF, 0xE0, 0x0F,        // XOR A; LDH (IF),A
      0x3E, 0x10, 0xE0, 0x00,  // LD A,$10; LDH (P1),A  (bit 5 low: A B Select Start)
      0x10, 0x00,              // STOP
      0xF0, 0x00, 0x47,        // LDH A,(P1); LD B,A
      0x18, 0xFE,              // JR -2
  };
  CHECK(gb.load(make_rom(0x00, 0x00, code), error));
  gb.run_frame();
  CHECK(gb.cpu().stopped());
  gb.set_buttons(GameBoy::Up);  // not in the selected group: no effect
  gb.run_frame();
  CHECK(gb.cpu().stopped());
  gb.set_buttons(GameBoy::Up | GameBoy::Start);
  gb.run_frame();
  CHECK(!gb.cpu().stopped());
  CHECK_EQ(gb.peek(0xFF0F) & 0x10, 0x10);  // the joypad interrupt was requested
  CHECK_EQ(gb.cpu().regs().b, 0xD7);       // $C0 | select $10 | Start (bit 3) low
}

void test_boot_rom() {
  GameBoy gb;
  std::string error;
  std::vector<u8> boot(256, 0x00);  // NOPs, then LD A,1; LDH ($50),A at $FC: lands on $0100
  boot[0xFC] = 0x3E;
  boot[0xFD] = 0x01;
  boot[0xFE] = 0xE0;
  boot[0xFF] = 0x50;
  CHECK(!gb.set_boot_rom(std::vector<u8>(100, 0)));
  CHECK(!gb.has_boot_rom());
  CHECK(gb.set_boot_rom(boot));
  std::vector<u8> rom = make_rom(0x00, 0x00, {0x18, 0xFE});
  rom[0x00FC] = 0x77;
  CHECK(gb.load(rom, error));
  CHECK_EQ(gb.cpu().regs().pc, 0x0000);
  CHECK_EQ(gb.peek(0x00FC), 0x3E);  // the boot ROM
  for (int i = 0; i < 1000 && gb.cpu().regs().pc != 0x0100; ++i) gb.cpu().step();
  CHECK_EQ(gb.cpu().regs().pc, 0x0100);
  CHECK_EQ(gb.peek(0x00FC), 0x77);  // the cartridge from now on
  CHECK(gb.set_boot_rom({}));
  gb.power_on();
  CHECK_EQ(gb.cpu().regs().pc, 0x0100);  // without one: the hand-over state
  CHECK_EQ(gb.peek(0xFF00), 0xCF);
}

void test_states() {
  GameBoy gb;
  std::string error;
  // A busy loop: count in WRAM, with the timer running and its interrupt on.
  const std::vector<u8> code = {
      0x3E, 0x05, 0xE0, 0x07,  // LD A,$05; LDH (TAC),A
      0x3E, 0x04, 0xE0, 0xFF,  // LD A,$04; LDH (IE),A
      0xFB,                    // EI
      0x21, 0x00, 0xC0,        // LD HL,$C000
      0x34, 0x18, 0xFD,        // INC (HL); JR -3
  };
  std::vector<u8> rom = make_rom(0x00, 0x00, code);
  rom[0x50] = 0xD9;  // RETI
  CHECK(gb.load(rom, error));
  for (int i = 0; i < 10; ++i) gb.run_frame();
  std::vector<u8> state;
  {
    Archive save(state, Archive::Mode::Save);
    gb.serialize(save);
  }
  for (int i = 0; i < 10; ++i) gb.run_frame();
  std::vector<u8> after_a;
  {
    Archive save(after_a, Archive::Mode::Save);
    gb.serialize(save);
  }
  GameBoy other;
  CHECK(other.load(rom, error));
  {
    Archive load(state, Archive::Mode::Load);
    other.serialize(load);
    CHECK(load.ok());
  }
  for (int i = 0; i < 10; ++i) other.run_frame();
  std::vector<u8> after_b;
  {
    Archive save(after_b, Archive::Mode::Save);
    other.serialize(save);
  }
  CHECK(after_a == after_b);
  CHECK(gb.peek(0xC000) == other.peek(0xC000));
}

void test_cgb() {
  const std::vector<u8> code = {
      0xAF, 0xE0, 0x40,                    // LCD off
      0x3E, 0x02, 0xE0, 0x70,              // SVBK 2
      0x3E, 0x22, 0xEA, 0x00, 0xD0,        //   ($D000) = $22
      0x3E, 0x03, 0xE0, 0x70,              // SVBK 3
      0x3E, 0x33, 0xEA, 0x00, 0xD0,        //   ($D000) = $33
      0xAF, 0xE0, 0x70,                    // SVBK 0 (= bank 1)
      0x3E, 0x11, 0xEA, 0x00, 0xD0,        //   ($D000) = $11
      0x3E, 0x02, 0xE0, 0x70,              // SVBK 2
      0xFA, 0x00, 0xD0, 0x47,              //   B = ($D000)
      0x3E, 0x01, 0xE0, 0x4F,              // VBK 1
      0x3E, 0x99, 0xEA, 0x00, 0x80,        //   ($8000) = $99
      0xAF, 0xE0, 0x4F,                    // VBK 0
      0x3E, 0x55, 0xEA, 0x00, 0x80,        //   ($8000) = $55
      0x3E, 0x01, 0xE0, 0x4F,              // VBK 1
      0xFA, 0x00, 0x80, 0x4F,              //   C = ($8000)
      0xAF, 0xE0, 0x4F,                    // VBK 0
      0x3E, 0x02, 0xE0, 0x51, 0xAF, 0xE0, 0x52,  // general DMA: $0200 ...
      0x3E, 0x81, 0xE0, 0x53, 0xAF, 0xE0, 0x54,  //   ... to $8100,
      0x3E, 0x01, 0xE0, 0x55,              //   2 blocks
      0xF0, 0x55, 0x57,                    // D = HDMA5
      0x3E, 0x01, 0xE0, 0x4D, 0x10, 0x00,  // KEY1 = 1; STOP (the speed switch)
      0xF0, 0x4D, 0x5F,                    // E = KEY1
      0x3E, 0x91, 0xE0, 0x40,              // LCD on
      0x3E, 0x02, 0xE0, 0x51, 0x3E, 0x40, 0xE0, 0x52,  // H-blank DMA: $0240 ...
      0x3E, 0x82, 0xE0, 0x53, 0xAF, 0xE0, 0x54,        //   ... to $8200,
      0x3E, 0x81, 0xE0, 0x55,              //   2 blocks
      0x18, 0xFE,                          // JR -2
  };
  std::vector<u8> rom = make_rom(0x00, 0x00, {0x00, 0xC3, 0x50, 0x01});  // JP $0150
  rom[0x143] = 0x80;
  std::memcpy(&rom[0x150], code.data(), code.size());
  for (int i = 0; i < 0x80; ++i) rom[0x200 + i] = u8(i * 3 + 1);
  GameBoy gb;
  gb.set_model(GameBoy::Model::Cgb);
  std::string error;
  CHECK(gb.load(rom, error));
  CHECK(gb.cgb_mode());
  for (int i = 0; i < 5; ++i) gb.run_frame();
  const auto& r = gb.cpu().regs();
  CHECK_EQ(r.b, 0x22);  // WRAM bank 2 kept apart from 1 and 3
  CHECK_EQ(r.c, 0x99);  // VRAM bank 1 kept apart from 0
  CHECK_EQ(r.d, 0xFF);  // the general DMA done at once
  CHECK_EQ(r.e, 0xFE);  // double speed, no switch armed
  CHECK(gb.double_speed());
  const u8* vram = gb.ppu().vram();
  CHECK_EQ(vram[0x0000], 0x55);
  CHECK_EQ(vram[0x2000], 0x99);
  bool gdma = true, hdma = true;
  for (int i = 0; i < 0x20; ++i) {
    gdma = gdma && vram[0x100 + i] == rom[0x200 + i];
    hdma = hdma && vram[0x200 + i] == rom[0x240 + i];
  }
  CHECK(gdma);
  CHECK(hdma);  // (two lines' H-blanks)
  CHECK_EQ(gb.peek(0xFF55), 0xFF);
  // In double speed a frame is twice the CPU's M-cycles.
  const u64 before = gb.cycles();
  gb.run_frame();
  const u64 spent = gb.cycles() - before;
  CHECK(spent > 35000 && spent < 35200);
  // A state keeps all of it.
  std::vector<u8> state;
  {
    Archive save(state, Archive::Mode::Save);
    gb.serialize(save);
  }
  GameBoy other;
  other.set_model(GameBoy::Model::Cgb);
  CHECK(other.load(rom, error));
  {
    Archive load(state, Archive::Mode::Load);
    other.serialize(load);
    CHECK(load.ok());
  }
  CHECK(other.double_speed());
  CHECK_EQ(other.ppu().vram()[0x2000], 0x99);
  // A Color-only game is refused on the DMG.
  rom[0x143] = 0xC0;
  GameBoy dmg;
  CHECK(!dmg.load(rom, error));
}

// A window at WX = 7 starts at the screen's left edge whatever SCX's fine
// scroll (Link's Awakening's HUD shifted 4 pixels every other frame while the
// screen scrolled sideways).
void test_window_fine_scroll() {
  const std::vector<u8> code = {
      0xAF, 0xE0, 0x40,                    // LCD off
      0x21, 0x10, 0x80, 0x06, 0x08,        // HL = $8010 (tile 1), B = 8
      0x3E, 0x80, 0x22, 0x22, 0x05, 0x20, 0xFB,  // each row: its left pixel colour 3
      0x21, 0x00, 0x9C, 0x01, 0x00, 0x04,  // the $9C00 map ...
      0x3E, 0x01, 0x22, 0x0B, 0x78, 0xB1, 0x20, 0xF8,  // ... all tile 1
      0x3E, 0x04, 0xE0, 0x43,              // SCX = 4
      0xAF, 0xE0, 0x4A,                    // WY = 0
      0x3E, 0x07, 0xE0, 0x4B,              // WX = 7
      0x3E, 0xE4, 0xE0, 0x47,              // BGP
      0x3E, 0xF1, 0xE0, 0x40,              // LCD on: window at $9C00, tiles at $8000
      0x18, 0xFE,
  };
  std::vector<u8> rom = make_rom(0x00, 0x00, {0x00, 0xC3, 0x50, 0x01});
  std::memcpy(&rom[0x150], code.data(), code.size());
  for (GameBoy::Model model : {GameBoy::Model::Dmg, GameBoy::Model::Cgb}) {
    GameBoy gb;
    gb.set_model(model);
    std::string error;
    CHECK(gb.load(rom, error));
    for (int i = 0; i < 4; ++i) gb.run_frame();
    const u16* px = gb.ppu().frame();
    const bool cgb = model == GameBoy::Model::Cgb;
    auto dark = [&](int x) { return cgb ? px[70 * 160 + x] != 0xFFFF : (px[70 * 160 + x] & 3) == 3; };
    CHECK(dark(0));
    CHECK(!dark(1));
    CHECK(!dark(4));
    CHECK(dark(8));
  }
}

// PCM12 ($FF76): the squares' output levels, on the Color only. (They read past
// an array's end until v0.6.0.)
void test_pcm_registers() {
  GameBoy gb;
  gb.set_model(GameBoy::Model::Cgb);
  std::string error;
  CHECK(gb.load(make_rom(0x00, 0x00, {0x18, 0xFE}), error));
  gb.write(0xFF26, 0x00);
  gb.write(0xFF26, 0x80);
  gb.write(0xFF16, 0xC0);  // channel 2: 3/4 duty, volume 10
  gb.write(0xFF17, 0xA0);
  gb.write(0xFF18, 0xFF);
  gb.write(0xFF19, 0x87);
  int high = 0, low = 0;
  for (int i = 0; i < 80; ++i) {
    const u8 v = gb.read(0xFF76);
    CHECK(v == 0xA0 || v == 0x00);
    ++(v ? high : low);
  }
  CHECK(high > 50 && low > 10);
  CHECK_EQ(gb.read(0xFF77), 0x00);
}

}  // namespace

int main() {
  test_rtc();
  test_rumble_and_refusals();
  test_joypad();
  test_boot_rom();
  test_states();
  test_cgb();
  test_window_fine_scroll();
  test_pcm_registers();
  return test_exit_code("gb_system_test");
}
