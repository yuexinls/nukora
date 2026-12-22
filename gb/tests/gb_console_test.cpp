// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// The Game Boy as the frontend sees it (GbConsole): found by the registry,
// the picture in each palette, LCD ghosting, silence at the right rate, the
// controls, the battery region (with the clock's footer), save states,
// options, and what is refused. The Game Boy Color: which games go to it,
// its colours (raw and corrected), and colourising without cgb_boot.bin.
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "common/tests/test_util.h"
#include "frontend/cores.h"
#include "gb/core/gb_console.h"

using namespace emu;
using emu::gb::GbConsole;

namespace {

const u8 kLogo[48] = {0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B, 0x03, 0x73, 0x00, 0x83, 0x00, 0x0C, 0x00, 0x0D,
                      0x00, 0x08, 0x11, 0x1F, 0x88, 0x89, 0x00, 0x0E, 0xDC, 0xCC, 0x6E, 0xE6, 0xDD, 0xDD, 0xD9, 0x99,
                      0xBB, 0xBB, 0x67, 0x63, 0x6E, 0x0E, 0xEC, 0xCC, 0xDD, 0xDC, 0x99, 0x9F, 0xBB, 0xB9, 0x33, 0x3E};

std::vector<u8> make_rom(u8 type, u8 ram_code, const std::vector<u8>& code, u8 cgb = 0) {
  std::vector<u8> rom(0x8000, 0x00);
  std::memcpy(&rom[0x100], code.data(), code.size());
  std::memcpy(&rom[0x104], kLogo, sizeof kLogo);
  std::memcpy(&rom[0x134], "NUKORA TEST", 11);
  rom[0x143] = cgb;
  rom[0x147] = type;
  rom[0x149] = ram_code;
  return rom;
}

// Fills the BG map with tile 1 (all colour 3) and loops: a black screen.
const std::vector<u8> kBlackScreen = {
    0x00, 0xC3, 0x50, 0x01,  // NOP; JP $0150
};
std::vector<u8> black_rom(u8 type = 0x00, u8 ram = 0x00, u8 cgb = 0x00) {
  std::vector<u8> rom = make_rom(type, ram, kBlackScreen, cgb);
  const std::vector<u8> code = {
      0xAF, 0xE0, 0x40,                    // XOR A; LDH (LCDC),A  (LCD off)
      // (On a Color: BG palette 0, colour 3 = pure red $001F. Ignored on a DMG.)
      0x3E, 0x86, 0xE0, 0x68,              // LD A,$86; LDH (BCPS),A
      0x3E, 0x1F, 0xE0, 0x69,              // LD A,$1F; LDH (BCPD),A
      0xAF, 0xE0, 0x69,                    // XOR A; LDH (BCPD),A
      0x21, 0x10, 0x80, 0x06, 0x10,        // LD HL,$8010; LD B,16
      0x3E, 0xFF, 0x22, 0x05, 0x20, 0xFC,  // LD A,$FF; LD (HL+),A; DEC B; JR NZ,-4  (tile 1)
      0x21, 0x00, 0x98, 0x01, 0x00, 0x04,  // LD HL,$9800; LD BC,$0400
      0x3E, 0x01, 0x22, 0x0B, 0x78, 0xB1, 0x20, 0xF8,  // LD A,1; LD (HL+),A; DEC BC; LD A,B; OR C; JR NZ
      0x3E, 0x91, 0xE0, 0x40,              // LD A,$91; LDH (LCDC),A
      0x18, 0xFE,                          // JR -2
  };
  std::memcpy(&rom[0x150], code.data(), code.size());
  return rom;
}

void test_registry() {
  CoreRegistry reg;
  frontend::register_cores(reg);
  const std::vector<u8> rom = black_rom();
  std::string error;
  const CoreEntry* e = reg.detect(rom.data(), rom.size(), "game.gb", error);
  CHECK(e && e->info.id == "gb");
  e = reg.detect(rom.data(), rom.size(), "game.nes", error);
  CHECK(!e || e->info.id != "gb");
  // Colour games (dual-mode or Color-only) go to "gbc", whatever the extension.
  const std::vector<u8> dual = black_rom(0, 0, 0x80), only = black_rom(0, 0, 0xC0);
  e = reg.detect(dual.data(), dual.size(), "game.gb", error);
  CHECK(e && e->info.id == "gbc");
  e = reg.detect(only.data(), only.size(), "game.gbc", error);
  CHECK(e && e->info.id == "gbc");
  e = reg.detect(rom.data(), rom.size(), "game.gbc", error);  // (an original game named .gbc)
  CHECK(e && e->info.id == "gbc");
}

void test_color() {
  GbConsole c(true);
  std::string error;
  const std::vector<u8> rom = black_rom(0, 0, 0xC0);
  CHECK(c.load(rom.data(), rom.size(), error));
  CHECK(c.system().id == "gbc");
  for (int i = 0; i < 10; ++i) c.run_frame();
  CHECK_EQ(c.video().pixels[80 * 160 + 80], 0xC9002Eu);  // red as the Color's screen showed it
  CHECK(c.set_option("color_correction", 0));
  CHECK_EQ(c.video().pixels[80 * 160 + 80], 0xFF0000u);  // raw
  // Save states carry the Color's state (palettes, banks).
  std::vector<u8> state;
  c.save_state(state);
  GbConsole d(true);
  CHECK(d.set_option("color_correction", 0));
  CHECK(d.load(rom.data(), rom.size(), error));
  CHECK(d.load_state(state));
  d.run_frame();
  CHECK_EQ(d.video().pixels[80 * 160 + 80], 0xFF0000u);
  // An original game on "gbc" runs in compatibility mode: the DMG shades through grey.
  GbConsole e(true);
  const std::vector<u8> dmg = black_rom();
  CHECK(e.load(dmg.data(), dmg.size(), error));
  CHECK(e.set_option("color_correction", 0));
  for (int i = 0; i < 10; ++i) e.run_frame();
  CHECK_EQ(e.video().pixels[80 * 160 + 80], 0x000000u);
  // Colourising without cgb_boot.bin: off, the game runs as on a DMG (green).
  GbConsole f;
  CHECK(f.set_option("colorize", 1));
  f.set_firmware_dir("/nonexistent");
  CHECK(f.load(dmg.data(), dmg.size(), error));
  for (int i = 0; i < 10; ++i) f.run_frame();
  CHECK_EQ(f.video().pixels[80 * 160 + 80], 0x0F380Fu);
}

void test_picture_and_sound() {
  GbConsole c;
  std::string error;
  const std::vector<u8> rom = black_rom();
  CHECK(c.load(rom.data(), rom.size(), error));
  CHECK(c.system().id == "gb");
  CHECK(c.frame_rate() > 59.72 && c.frame_rate() < 59.73);
  for (int i = 0; i < 10; ++i) c.run_frame();
  VideoFrame v = c.video();
  CHECK(v.width == 160 && v.height == 144 && v.display_width == 160);
  CHECK_EQ(v.pixels[80 * 160 + 80], 0x0F380Fu);  // green, darkest
  CHECK(c.set_option("palette", 1));
  c.run_frame();
  CHECK_EQ(c.video().pixels[0], 0x000000u);  // grey, darkest
  // Ghosting: the first frame of a change is halfway.
  CHECK(c.set_option("lcd_ghosting", 1));
  CHECK(c.set_option("palette", 1));
  c.run_frame();
  CHECK_EQ(c.video().pixels[0], 0x000000u);  // (unchanged picture: stays)
  // A picture that alternates every frame (BGP inverted each V-blank, as a
  // game flickers a sprite) stays at a steady half with ghosting.
  {
    std::vector<u8> flick = black_rom();
    size_t end = 0x150;
    while (!(flick[end] == 0x18 && flick[end + 1] == 0xFE)) ++end;
    flick[end] = 0xC3, flick[end + 1] = 0x00, flick[end + 2] = 0x02;  // JP $0200
    const std::vector<u8> loop = {
        0xF0, 0x44, 0xFE, 0x90, 0x20, 0xFA,  // wait for LY = 144
        0xF0, 0x47, 0x2F, 0xE0, 0x47,        // BGP = ~BGP
        0xF0, 0x44, 0xFE, 0x90, 0x28, 0xFA,  // wait for LY != 144
        0x18, 0xED,                          // again
    };
    std::memcpy(&flick[0x200], loop.data(), loop.size());
    GbConsole g;
    CHECK(g.load(flick.data(), flick.size(), error));
    CHECK(g.set_option("lcd_ghosting", 1));
    for (int i = 0; i < 20; ++i) g.run_frame();
    const u32 one = g.video().pixels[80 * 160 + 80];
    g.run_frame();
    const u32 two = g.video().pixels[80 * 160 + 80];
    CHECK_EQ(one, two);
    CHECK_EQ(one, 0x557A0Fu);  // halfway between the darkest and lightest green
    // Realistic: lines a third or two thirds of the way, in turn, and as steady.
    CHECK(g.set_option("lcd_ghosting", 2));
    g.run_frame();
    const auto line = [&](int y) { return g.video().pixels[y * 160 + 80]; };
    const u32 even = line(80), odd = line(81);
    CHECK(even != odd);
    CHECK(even == line(82) && odd == line(83));
    CHECK((even == 0x3E640Fu && odd == 0x6C900Fu) || (odd == 0x3E640Fu && even == 0x6C900Fu));
    g.run_frame();
    CHECK(line(80) == even && line(81) == odd);
    CHECK(!g.set_option("lcd_ghosting", 3));
    CHECK(g.set_option("lcd_ghosting", 0));
    g.run_frame();
    const u32 three = g.video().pixels[80 * 160 + 80];
    g.run_frame();
    CHECK(three != g.video().pixels[80 * 160 + 80]);  // (without: it flickers)
  }
  // 48000 samples a second.
  std::vector<s16> buf(48000 * 2, 123);
  size_t got = c.drain_audio(buf.data(), buf.size() / 2);
  for (int i = 0; i < 60; ++i) c.run_frame();
  got = c.drain_audio(buf.data(), buf.size() / 2);
  CHECK(got > 48000 - 900 && got < 48000 + 900);  // ~ one second
  CHECK(!c.set_option("palette", 7));
  CHECK_EQ(c.options().size(), 10u);
}

// Channel 1 playing an A: frequency value 1750, 131072 / (2048 - 1750) = 439.8 Hz,
// half duty, full volume, both sides. The output's pitch, from its zero
// crossings over a second, and its level.
void test_tone() {
  std::vector<u8> rom = make_rom(0x00, 0x00, kBlackScreen);
  const std::vector<u8> code = {
      0x3E, 0x80, 0xE0, 0x26,  // NR52: on
      0x3E, 0x77, 0xE0, 0x24,  // NR50: full volume
      0x3E, 0x11, 0xE0, 0x25,  // NR51: channel 1 left and right
      0x3E, 0x80, 0xE0, 0x11,  // NR11: 50% duty
      0x3E, 0xF0, 0xE0, 0x12,  // NR12: volume 15, no envelope
      0x3E, 0xD6, 0xE0, 0x13,  // NR13: 1750 & $FF
      0x3E, 0x86, 0xE0, 0x14,  // NR14: trigger, 1750 >> 8
      0x18, 0xFE,
  };
  std::memcpy(&rom[0x150], code.data(), code.size());
  GbConsole c;
  std::string error;
  CHECK(c.load(rom.data(), rom.size(), error));
  for (int i = 0; i < 30; ++i) c.run_frame();  // (let the capacitor settle)
  std::vector<s16> buf(48000 * 2);
  c.drain_audio(buf.data(), buf.size() / 2);
  for (int i = 0; i < 60; ++i) c.run_frame();
  const size_t n = c.drain_audio(buf.data(), buf.size() / 2);
  int crossings = 0, peak = 0;
  for (size_t i = 1; i < n; ++i) {
    crossings += (buf[i * 2 - 2] < 0) != (buf[i * 2] < 0);
    peak = std::max(peak, std::abs(int(buf[i * 2])));
    CHECK_EQ(buf[i * 2], buf[i * 2 + 1]);  // (the same on both sides)
  }
  const double hz = crossings / 2.0 * 48000.0 / double(n);
  CHECK(hz > 436 && hz < 444);
  CHECK(peak > 3000 && peak < 32767);
  // Switched off: silence after the capacitor has drained.
  rom[0x151] = 0x00;  // (NR52 written 0)
  GbConsole off;
  CHECK(off.load(rom.data(), rom.size(), error));
  for (int i = 0; i < 60; ++i) off.run_frame();
  off.drain_audio(buf.data(), buf.size() / 2);
  off.run_frame();
  const size_t m = off.drain_audio(buf.data(), buf.size() / 2);
  bool quiet = m > 0;
  for (size_t i = 0; i < m * 2; ++i) quiet = quiet && std::abs(int(buf[i])) < 64;
  CHECK(quiet);
}

void test_controls_and_states() {
  GbConsole c;
  std::string error;
  const std::vector<u8> rom = black_rom();
  CHECK(c.load(rom.data(), rom.size(), error));
  const auto ports = c.ports();
  CHECK(ports.size() == 1 && ports[0].devices[0].inputs.size() == 8);
  InputState in;
  in.values[4] = 1;  // A
  in.values[0] = 1;  // Right
  in.values[1] = 1;  // Left (cancels Right)
  c.set_input(0, in);
  for (int i = 0; i < 5; ++i) c.run_frame();
  std::vector<u8> state;
  c.save_state(state);
  CHECK(!state.empty());
  for (int i = 0; i < 5; ++i) c.run_frame();
  std::vector<u8> later;
  c.save_state(later);
  CHECK(c.load_state(state));
  for (int i = 0; i < 5; ++i) c.run_frame();
  std::vector<u8> again;
  c.save_state(again);
  CHECK(again == later);
  CHECK(!c.load_state(std::vector<u8>(state.begin(), state.begin() + 20)));  // cut: refused, nothing changed
  // Another game's state is refused.
  GbConsole other;
  std::vector<u8> rom2 = rom;
  rom2[0x7FFF] = 1;
  CHECK(other.load(rom2.data(), rom2.size(), error));
  CHECK(!other.load_state(state));
}

// A game made for the Super Game Boy: in one only when asked, with its picture,
// speed and four players; its states are that machine's.
void test_super() {
  std::vector<u8> rom = black_rom();
  std::string error;
  GbConsole plain;
  CHECK(plain.set_option("super_game_boy", 1));
  CHECK(plain.load(rom.data(), rom.size(), error) && plain.video().width == 160);  // (the header does not ask for one)
  rom[0x146] = 0x03;
  rom[0x14B] = 0x33;
  CHECK(plain.load(rom.data(), rom.size(), error) && plain.video().width == 256 && plain.video().height == 224);
  CHECK(plain.ports().size() == 4 && plain.system().id == "gb" && plain.system().pixel_aspect > 1.1);
  CHECK(plain.frame_rate() > 61.1 && plain.frame_rate() < 61.2);
  std::vector<s16> buf(8192);
  size_t second = 0;
  for (int i = 0; i < 66; ++i) {
    plain.run_frame();
    if (i <= 5) second = 0;  // (the game switches the screen off and on: odd first frames)
    second += plain.drain_audio(buf.data(), buf.size() / 2);
  }
  CHECK(second > 47600 && second < 48300);  // (its faster clock is heard, not lengthened)
  CHECK(plain.video().pixels[112 * 256 + 128] != 0);
  std::vector<u8> state;
  plain.save_state(state);
  CHECK(plain.load_state(state));
  GbConsole two;
  two.set_option("super_game_boy", 2);
  CHECK(two.load(rom.data(), rom.size(), error) && two.frame_rate() < 59.8 && !two.load_state(state));
  two.set_option("super_game_boy", 0);
  CHECK(two.load(rom.data(), rom.size(), error) && two.video().width == 160 && two.ports().size() == 1);
  // Color games that support both: on the Color unless asked; Color-only ones always.
  std::vector<u8> both = black_rom(0x00, 0x00, 0x80);
  both[0x146] = 0x03;
  both[0x14B] = 0x33;
  GbConsole color(true);
  color.set_option("super_game_boy", 2);
  CHECK(color.load(both.data(), both.size(), error) && color.video().width == 160);
  color.set_option("super_dual", 1);
  CHECK(color.load(both.data(), both.size(), error) && color.video().width == 256);
  both[0x143] = 0xC0;
  CHECK(color.load(both.data(), both.size(), error) && color.video().width == 160);
}

void test_battery() {
  GbConsole c;
  std::string error;
  c.set_clock_time(946728000);
  const std::vector<u8> rom = black_rom(0x10, 0x03);  // MBC3 + clock + RAM + battery
  CHECK(c.load(rom.data(), rom.size(), error));
  bool found = false;
  for (const MemoryRegion& r : c.memory_regions()) {
    if (r.id != "sram") continue;
    found = true;
    CHECK(r.persistent && r.file_ext == "sav");
    CHECK_EQ(r.size, 32u * 1024 + 48);
    u64 stamp = 0;
    for (int i = 0; i < 8; ++i) stamp |= u64(r.data[32 * 1024 + 40 + size_t(i)]) << (8 * i);
    CHECK_EQ(stamp, 946728000u);
  }
  CHECK(found);
  // Without a battery: the RAM is there, not persistent.
  GbConsole d;
  const std::vector<u8> rom2 = black_rom(0x02, 0x02);  // MBC1 + RAM
  CHECK(d.load(rom2.data(), rom2.size(), error));
  for (const MemoryRegion& r : d.memory_regions())
    if (r.id == "sram") CHECK(!r.persistent && r.size == 8192);
}

void test_refusals() {
  GbConsole c;
  std::string error;
  const std::vector<u8> cgb = make_rom(0x00, 0x00, kBlackScreen, 0xC0);
  CHECK(!c.load(cgb.data(), cgb.size(), error));
  CHECK(error.find("Game Boy Color") != std::string::npos);
  const std::vector<u8> huc = make_rom(0xFF, 0x00, kBlackScreen);
  CHECK(!c.load(huc.data(), huc.size(), error));
  CHECK(error.find("HuC1") != std::string::npos);
  CHECK(!c.loaded());
  // A boot ROM that is not there: the game starts anyway.
  CHECK(c.set_option("boot_rom", 1));
  c.set_firmware_dir("/nonexistent");
  const std::vector<u8> rom = black_rom();
  CHECK(c.load(rom.data(), rom.size(), error));
}

const MemoryRegion* region(const std::vector<MemoryRegion>& all, const std::string& id) {
  for (const MemoryRegion& r : all)
    if (r.id == id) return &r;
  return nullptr;
}

// What cheats and achievements see: the banked windows follow the game, single
// banks have their own addresses, nothing mapped overlaps; and Game Genie patches.
void test_memory_and_patches() {
  GbConsole c(true);
  std::string error;
  std::vector<u8> rom = black_rom(0x1B, 0x03, 0x80);  // MBC5 + RAM (4 banks) + battery, Color
  CHECK(c.load(rom.data(), rom.size(), error));
  gb::GameBoy& gb = c.gameboy();
  gb.write(0xFF70, 3);  // work RAM bank 3
  gb.write(0xD010, 0x33);
  gb.write(0x0000, 0x0A);  // cartridge RAM on, bank 2
  gb.write(0x4000, 2);
  gb.write(0xA010, 0x22);
  auto all = c.memory_regions();
  CHECK_EQ(region(all, "wram_d000")->data[0x10], 0x33);
  CHECK_EQ(region(all, "wram_bank3")->data[0x10], 0x33);
  CHECK_EQ(region(all, "wram")->data[0x3010], 0x33);
  CHECK_EQ(region(all, "sram_a000")->data[0x10], 0x22);
  CHECK_EQ(region(all, "sram_bank2")->data[0x10], 0x22);
  CHECK_EQ(region(all, "sram")->data[0x4010], 0x22);
  gb.write(0xFF70, 1);
  gb.write(0x4000, 0);
  all = c.memory_regions();
  CHECK(region(all, "wram_d000")->data == region(all, "wram_bank1")->data);
  CHECK(region(all, "sram_a000")->data == region(all, "sram_bank0")->data);
  for (const MemoryRegion& a : all)
    for (const MemoryRegion& b : all)
      if (&a != &b && a.mapped && b.mapped) CHECK(a.address + a.size <= b.address || b.address + b.size <= a.address);
  c.run_frame();
  CHECK_EQ(region(c.memory_regions(), "io")->data[0x40], 0x91);  // LCDC, as the game set it

  // A clock register in the cartridge RAM's window: no RAM there for a cheat to hit.
  GbConsole clock;
  const std::vector<u8> rtc = black_rom(0x10, 0x03);
  CHECK(clock.load(rtc.data(), rtc.size(), error));
  clock.gameboy().write(0x4000, 0x08);
  CHECK(region(clock.memory_regions(), "sram_a000") == nullptr);

  // Read patches: the cartridge's ROM only, the compare honoured, gone with a new game.
  const u8 real = gb.read(0x0150);
  CHECK(c.set_read_patches({{0x0150, u8(real + 1), -1}, {0xC000, 0x77, -1}}));
  gb.write(0xC000, 1);
  CHECK_EQ(gb.read(0x0150), u8(real + 1));
  CHECK_EQ(gb.read(0xC000), 1);
  CHECK(c.set_read_patches({{0x0150, 0x99, real ^ 1}}));
  CHECK_EQ(gb.read(0x0150), real);
  CHECK(c.set_read_patches({{0x0150, 0x99, real}}));
  CHECK_EQ(gb.read(0x0150), 0x99);
  CHECK(c.load(rom.data(), rom.size(), error));
  CHECK_EQ(c.gameboy().read(0x0150), real);
}

}  // namespace

int main() {
  test_registry();
  test_picture_and_sound();
  test_tone();
  test_color();
  test_controls_and_states();
  test_super();
  test_battery();
  test_refusals();
  test_memory_and_patches();
  return test_exit_code("gb_console_test");
}
