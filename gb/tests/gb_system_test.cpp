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

}  // namespace

int main() {
  test_rtc();
  test_rumble_and_refusals();
  test_joypad();
  test_boot_rom();
  test_states();
  return test_exit_code("gb_system_test");
}
