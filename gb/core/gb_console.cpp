// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "gb/core/gb_console.h"

#include <string>
#include <algorithm>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "common/archive.h"

namespace emu::gb {

namespace {

constexpr u32 kStateMagic = 0x42474D44;  // "DMGB"
constexpr u32 kStateVersion = 2;  // (2: M32, the Color's state and the model)

u32 crc32(const std::vector<u8>& data) {
  u32 crc = ~0u;
  for (u8 b : data) {
    crc ^= b;
    for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
  }
  return ~crc;
}

// The four shades, lightest first.
constexpr u32 kPalettes[3][4] = {
    {0x9BBC0F, 0x8BAC0F, 0x306230, 0x0F380F},  // the DMG's green
    {0xFFFFFF, 0xAAAAAA, 0x555555, 0x000000},  // grey
    {0xC4CFA1, 0x8B956D, 0x4D533C, 0x1F1F1F},  // the Game Boy Pocket's
};

}  // namespace

GbConsole::GbConsole(bool color) : gb_(std::make_unique<GameBoy>()), color_(color) {
  resampler_.configure(Apu::kSampleRate, kOutputHz);
}

const SystemInfo& GbConsole::system() const {
  static const SystemInfo gb{"gb", "Game Boy", {"gb"}, 1.0};
  static const SystemInfo gbc{"gbc", "Game Boy Color", {"gbc"}, 1.0};
  return color_ ? gbc : gb;
}

std::vector<u8> GbConsole::read_firmware(const char* name) const {
  auto utf8 = [](const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); };
  std::ifstream f(utf8(firmware_dir_) / name, std::ios::binary);
  if (!f) return {};
  return std::vector<u8>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

bool GbConsole::load(const u8* data, size_t size, std::string& error) {
  const std::vector<u8> rom(data, data + size);
  if (!color_ && size > 0x143 && rom[0x143] == 0xC0) {
    error = "this game needs a Game Boy Color";
    return false;
  }
  auto fresh = std::make_unique<GameBoy>();
  // The model, and the player's boot ROM if wanted and there: a Color game
  // on the CGB; an original game on the DMG, or on the CGB through its boot
  // ROM to be colourised.
  bool cgb = color_;
  std::vector<u8> boot;
  if (!color_ && colorize_) {
    boot = read_firmware("cgb_boot.bin");
    if (boot.size() == 0x900) cgb = true;
    else boot.clear();
  }
  if (boot.empty() && boot_choice_ == 1) boot = read_firmware(cgb ? "cgb_boot.bin" : "dmg_boot.bin");
  fresh->set_model(cgb ? GameBoy::Model::Cgb : GameBoy::Model::Dmg);
  if (!boot.empty()) fresh->set_boot_rom(boot);
  if (!fresh->load(rom, error)) return false;
  // The battery file's clock footer counts in UTC seconds (as other emulators'
  // .sav files do); a recording gives a fixed time instead.
  fresh->cartridge().set_host_time(fixed_clock_ ? clock_time_ : s64(std::time(nullptr)));
  fresh->apu().set_clean_output(sound_ == 0);
  gb_ = std::move(fresh);
  rom_hash_ = crc32(rom);
  loaded_ = true;
  picture_.fill(cgb ? 0xFFFFFF : kPalettes[palette_][0]);
  previous_ = picture_;
  resampler_.clear();
  return true;
}

void GbConsole::reset() {
  // The Game Boy has no reset button: power-cycle (the battery RAM and the
  // clock live on).
  if (loaded_) gb_->power_on();
}

void GbConsole::run_frame() {
  if (!loaded_) return;
  gb_->cartridge().sync_save();  // (a .sav the frontend just loaded: take in its clock)
  gb_->run_frame();
  for (u16 i = 0; i < 0x80; ++i) io_view_[i] = gb_->peek(u16(0xFF00 + i));
  io_view_[0x80] = gb_->peek(0xFFFF);
  render();
  std::vector<s16>& s = gb_->apu().samples();
  resampler_.push(s.data(), s.size() / 2);
  s.clear();
}

void GbConsole::render() {
  const u16* px = gb_->ppu().frame();
  if (gb_->ppu().cgb_hardware()) {
    for (size_t i = 0; i < picture_.size(); ++i) {
      const int r = px[i] & 31, g = (px[i] >> 5) & 31, b = (px[i] >> 10) & 31;
      if (correction_) {
        // As the Color's screen showed them (byuu's colour emulation): the
        // channels bleed into each other and the brightest values flatten.
        const int rr = std::min(960, r * 26 + g * 4 + b * 2), gg = std::min(960, g * 24 + b * 8),
                  bb = std::min(960, r * 6 + g * 4 + b * 22);
        picture_[i] = u32(rr >> 2) << 16 | u32(gg >> 2) << 8 | u32(bb >> 2);
      } else {
        picture_[i] = u32(r << 3 | r >> 2) << 16 | u32(g << 3 | g >> 2) << 8 | u32(b << 3 | b >> 2);
      }
    }
  } else {
    const u32* pal = kPalettes[palette_];
    for (size_t i = 0; i < picture_.size(); ++i) picture_[i] = pal[px[i] & 3];
  }
  // Ghosting: each frame mixed with the last one as the game drew it (not as
  // last shown: blending into the blended picture made a sprite drawn every
  // other frame pulse, as BowWow's chain did).
  //  - simple: half and half;
  //  - realistic: the LCD drives odd and even lines the other way round, and
  //    swaps them every frame, so lines hold one third or two thirds of the
  //    new frame in turn. What flickers settles into fine horizontal lines,
  //    steady when it changes every frame.
  const u32 phase = u32(gb_->ppu().frames() & 1);
  for (size_t i = 0; i < picture_.size(); ++i) {
    const u32 now = picture_[i], before = previous_[i];
    previous_[i] = now;
    if (!ghosting_ || now == before) continue;
    if (ghosting_ == 1) {
      picture_[i] = ((now & 0xFEFEFE) >> 1) + ((before & 0xFEFEFE) >> 1) + (now & before & 0x010101);
    } else {
      const u32 w = 1 + ((u32(i / 160) ^ phase) & 1);  // thirds of the new frame
      u32 mixed = 0;
      for (int shift = 0; shift < 24; shift += 8)
        mixed |= (((now >> shift) & 0xFF) * w + ((before >> shift) & 0xFF) * (3 - w) + 1) / 3 << shift;
      picture_[i] = mixed;
    }
  }
}

VideoFrame GbConsole::video() const { return {picture_.data(), 160, 144, 160, 160, 144}; }

std::vector<PortDesc> GbConsole::ports() const {
  // In GameBoy::Button bit order.
  const DeviceDesc pad{"gb_pad",
                       "Game Boy controls",
                       {{"Right", false, {Role::Right}},
                        {"Left", false, {Role::Left}},
                        {"Up", false, {Role::Up}},
                        {"Down", false, {Role::Down}},
                        {"A", false, {Role::A}},
                        {"B", false, {Role::B}},
                        {"Select", false, {Role::Select}},
                        {"Start", false, {Role::Start}}}};
  return {{"Controls", {pad}}};
}

void GbConsole::set_input(int port, const InputState& state) {
  if (port != 0 || !loaded_) return;
  u8 mask = 0;
  for (int i = 0; i < 8; ++i)
    if (state.button(i)) mask |= u8(1 << i);
  // (The D-pad cannot press opposite directions at once; some games misbehave if it does.)
  if ((mask & GameBoy::Left) && (mask & GameBoy::Right)) mask &= u8(~(GameBoy::Left | GameBoy::Right));
  if ((mask & GameBoy::Up) && (mask & GameBoy::Down)) mask &= u8(~(GameBoy::Up | GameBoy::Down));
  gb_->set_buttons(mask);
}

void GbConsole::save_state(std::vector<u8>& out) {
  out.clear();
  if (!loaded_) return;
  Archive ar(out, Archive::Mode::Save);
  u32 magic = kStateMagic, version = kStateVersion, hash = rom_hash_;
  u8 model = u8(gb_->model());
  ar.io(magic);
  ar.io(version);
  ar.io(hash);
  ar.io(model);
  gb_->serialize(ar);
}

bool GbConsole::restore(const std::vector<u8>& in) {
  std::vector<u8> copy = in;
  Archive ar(copy, Archive::Mode::Load);
  u32 magic = 0, version = 0, hash = 0;
  u8 model = 0xFF;
  ar.io(magic);
  ar.io(version);
  ar.io(hash);
  ar.io(model);
  // (a state from the same game colourised or not is a different machine)
  if (!ar.ok() || magic != kStateMagic || version != kStateVersion || hash != rom_hash_ || model != u8(gb_->model()))
    return false;
  gb_->serialize(ar);
  return ar.ok() && ar.remaining() == 0;
}

bool GbConsole::load_state(const std::vector<u8>& in) {
  if (!loaded_) return false;
  std::vector<u8> backup;
  save_state(backup);
  if (restore(in)) {
    render();
    gb_->apu().samples().clear();
    resampler_.clear();
    return true;
  }
  restore(backup);
  return false;
}

std::vector<MemoryRegion> GbConsole::memory_regions() {
  std::vector<MemoryRegion> out;
  if (!loaded_) return out;
  const bool cgb = gb_->model() == GameBoy::Model::Cgb;
  u8* wram = gb_->wram();
  out.push_back({"wram", "Work RAM", wram, cgb ? 0x8000u : 0x2000u, false, "", false, 0});
  out.push_back({"wram_c000", "Work RAM (fixed)", wram, 0x1000, false, "", true, 0xC000});
  out.push_back({"wram_d000", "Work RAM (current bank)", wram + gb_->wram_bank() * 0x1000, 0x1000, false, "", true, 0xD000});
  if (cgb)
    for (u32 b = 1; b < 8; ++b)
      out.push_back({"wram_bank" + std::to_string(b), "Work RAM bank " + std::to_string(b), wram + b * 0x1000, 0x1000,
                     false, "", true, (0x90 + b) << 16 | 0xD000});
  out.push_back({"hram", "High RAM", gb_->hram(), 0x7F, false, "", true, 0xFF80});
  out.push_back({"vram", "Video RAM", gb_->ppu().vram(), cgb ? 0x4000u : 0x2000u, false, "", false, 0});
  out.push_back({"oam", "Sprite memory", gb_->ppu().oam(), 0xA0, false, "", false, 0});
  out.push_back({"io", "Hardware registers (a copy)", io_view_.data(), io_view_.size(), false, "", false, 0});
  Cartridge& cart = gb_->cartridge();
  if (cart.save_size()) {
    const bool battery = cart.has_battery();
    out.push_back({"sram", battery ? "Cartridge RAM (battery)" : "Cartridge RAM", cart.save_data(),
                   battery ? cart.save_size() : cart.ram_size(), battery, battery ? "sav" : "", false, 0});
  }
  if (const size_t ram = cart.ram_size()) {
    const size_t at = cart.ram_bank_offset();
    if (at < ram)
      out.push_back({"sram_a000", "Cartridge RAM (current bank)", cart.save_data() + at, std::min<size_t>(0x2000, ram - at),
                     false, "", true, 0xA000});
    for (u32 b = 0; b < 16 && b * 0x2000 < ram; ++b)
      out.push_back({"sram_bank" + std::to_string(b), "Cartridge RAM bank " + std::to_string(b),
                     cart.save_data() + b * 0x2000, std::min<size_t>(0x2000, ram - b * 0x2000), false, "", true,
                     (0x80 + b) << 16 | 0xA000});
  }
  return out;
}

std::vector<OptionDesc> GbConsole::options() const {
  return {
      {"palette", "Palette", {"Green (the DMG's screen)", "Grey", "Game Boy Pocket"}, palette_, false},
      {"lcd_ghosting", "LCD ghosting (blend frames)", {"Off", "Simple", "Realistic (line by line)"}, ghosting_, false},
      {"boot_rom", "Boot ROM (the logo)", {"Skip", "Run dmg_boot.bin / cgb_boot.bin if in the firmware folder"},
       boot_choice_, true},
      {"color_correction", "Colour correction", {"Off (raw colours)", "On (as the Color's screen)"}, correction_, false},
      {"colorize", "Colourise Game Boy games", {"Off", "On (needs cgb_boot.bin)"}, colorize_, true},
      {"sound", "Sound", {"Clean", "As the hardware (notes start with a click)"}, sound_, false},
  };
}

bool GbConsole::set_option(const std::string& id, int choice) {
  if (id == "palette" && choice >= 0 && choice <= 2) {
    palette_ = choice;
    if (loaded_) render(), render();  // (twice: the ghost of the old colours goes too)
    return true;
  }
  if (id == "lcd_ghosting" && choice >= 0 && choice <= 2) {
    ghosting_ = choice;
    return true;
  }
  if (id == "boot_rom" && (choice == 0 || choice == 1)) {
    boot_choice_ = choice;
    return true;
  }
  if (id == "color_correction" && (choice == 0 || choice == 1)) {
    correction_ = choice;
    if (loaded_) render(), render();  // (twice: the ghost of the old colours goes too)
    return true;
  }
  if (id == "sound" && (choice == 0 || choice == 1)) {
    sound_ = choice;
    gb_->apu().set_clean_output(sound_ == 0);
    return true;
  }
  if (id == "colorize" && (choice == 0 || choice == 1)) {
    colorize_ = choice;
    return true;
  }
  return false;
}

}  // namespace emu::gb
