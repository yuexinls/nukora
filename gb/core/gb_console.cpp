// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "gb/core/gb_console.h"

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "common/archive.h"

namespace emu::gb {

namespace {

constexpr u32 kStateMagic = 0x42474D44;  // "DMGB"
constexpr u32 kStateVersion = 1;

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

GbConsole::GbConsole() : gb_(std::make_unique<GameBoy>()) {}

const SystemInfo& GbConsole::system() const {
  static const SystemInfo info{"gb", "Game Boy", {"gb"}, 1.0};
  return info;
}

bool GbConsole::load(const u8* data, size_t size, std::string& error) {
  const std::vector<u8> rom(data, data + size);
  if (size > 0x143 && rom[0x143] == 0xC0) {
    error = "this game needs a Game Boy Color, which Nukora does not run yet";
    return false;
  }
  auto fresh = std::make_unique<GameBoy>();
  if (boot_choice_ == 1) {  // the player's boot ROM, if it is there
    auto utf8 = [](const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); };
    std::ifstream f(utf8(firmware_dir_) / "dmg_boot.bin", std::ios::binary);
    if (f) fresh->set_boot_rom(std::vector<u8>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()));
  }
  if (!fresh->load(rom, error)) return false;
  // The battery file's clock footer counts in UTC seconds (as other emulators'
  // .sav files do); a recording gives a fixed time instead.
  fresh->cartridge().set_host_time(fixed_clock_ ? clock_time_ : s64(std::time(nullptr)));
  gb_ = std::move(fresh);
  rom_hash_ = crc32(rom);
  loaded_ = true;
  picture_.fill(kPalettes[palette_][0]);
  previous_ = picture_;
  pending_samples_ = 0;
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
  render();
  pending_samples_ += kOutputHz / frame_rate() * rate_scale_;
}

void GbConsole::render() {
  previous_ = picture_;
  const u8* shades = gb_->ppu().frame();
  const u32* pal = kPalettes[palette_];
  for (size_t i = 0; i < picture_.size(); ++i) picture_[i] = pal[shades[i] & 3];
  if (ghosting_) {
    for (size_t i = 0; i < picture_.size(); ++i) {
      const u32 a = picture_[i], b = previous_[i];
      // Each channel halfway between this frame and the last.
      picture_[i] = ((a & 0xFEFEFE) >> 1) + ((b & 0xFEFEFE) >> 1) + (a & b & 0x010101);
    }
  }
}

VideoFrame GbConsole::video() const { return {picture_.data(), 160, 144, 160, 160, 144}; }

size_t GbConsole::drain_audio(s16* dst, size_t max_frames) {
  const size_t n = std::min(max_frames, size_t(pending_samples_));
  std::fill(dst, dst + n * 2, s16(0));
  pending_samples_ -= double(n);
  if (pending_samples_ > kOutputHz) pending_samples_ = 0;  // (nobody draining: drop)
  return n;
}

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
  ar.io(magic);
  ar.io(version);
  ar.io(hash);
  gb_->serialize(ar);
}

bool GbConsole::restore(const std::vector<u8>& in) {
  std::vector<u8> copy = in;
  Archive ar(copy, Archive::Mode::Load);
  u32 magic = 0, version = 0, hash = 0;
  ar.io(magic);
  ar.io(version);
  ar.io(hash);
  if (!ar.ok() || magic != kStateMagic || version != kStateVersion || hash != rom_hash_) return false;
  gb_->serialize(ar);
  return ar.ok() && ar.remaining() == 0;
}

bool GbConsole::load_state(const std::vector<u8>& in) {
  if (!loaded_) return false;
  std::vector<u8> backup;
  save_state(backup);
  if (restore(in)) {
    render();
    return true;
  }
  restore(backup);
  return false;
}

std::vector<MemoryRegion> GbConsole::memory_regions() {
  std::vector<MemoryRegion> out;
  if (!loaded_) return out;
  out.push_back({"wram", "Work RAM", gb_->wram(), 0x2000, false, "", true, 0xC000});
  out.push_back({"hram", "High RAM", gb_->hram(), 0x7F, false, "", true, 0xFF80});
  Cartridge& cart = gb_->cartridge();
  if (cart.save_size()) {
    const bool battery = cart.has_battery();
    out.push_back({"sram", battery ? "Cartridge RAM (battery)" : "Cartridge RAM", cart.save_data(),
                   battery ? cart.save_size() : cart.ram_size(), battery, battery ? "sav" : "", false, 0xA000});
  }
  return out;
}

std::vector<OptionDesc> GbConsole::options() const {
  return {
      {"palette", "Palette", {"Green (the DMG's screen)", "Grey", "Game Boy Pocket"}, palette_, false},
      {"lcd_ghosting", "LCD ghosting (blend frames)", {"Off", "On"}, ghosting_, false},
      {"boot_rom", "Boot ROM (the logo)", {"Skip", "Run dmg_boot.bin if it is in the firmware folder"}, boot_choice_, true},
  };
}

bool GbConsole::set_option(const std::string& id, int choice) {
  if (id == "palette" && choice >= 0 && choice <= 2) {
    palette_ = choice;
    if (loaded_) render(), previous_ = picture_;
    return true;
  }
  if (id == "lcd_ghosting" && (choice == 0 || choice == 1)) {
    ghosting_ = choice;
    return true;
  }
  if (id == "boot_rom" && (choice == 0 || choice == 1)) {
    boot_choice_ = choice;
    return true;
  }
  return false;
}

}  // namespace emu::gb
