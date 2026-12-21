// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>

#include "common/console.h"
#include "common/stereo_resampler.h"
#include "gb/core/gameboy.h"

namespace emu::gb {

// The Game Boy and the Game Boy Color as frontends see them
// (common/console.h): two systems, "gb" (original games) and "gbc" (games
// with the Color flag, dual-mode ones included). 160 x 144 square pixels at
// 59.73 frames a second; one controller; the cartridge's battery RAM (with
// the MBC3 clock's footer) as "<game>.sav"; save states. Sound: the APU's
// 131072 Hz resampled to 48 kHz.
//
// Options: the palette the four shades are shown in (green as the DMG's
// screen, grey, or the Game Boy Pocket's), LCD ghosting (each frame blended
// with the one before, as the slow LCD did: some games flicker sprites on
// purpose for transparency; simply, or line by line as the LCD refreshed), whether to run the boot ROM for the logo
// (dmg_boot.bin / cgb_boot.bin from the firmware folder), colour correction
// (the Color's 15-bit colours as its screen showed them, or raw), and
// colourising original games as a Game Boy Color does (runs cgb_boot.bin,
// which picks a palette by the game's title; without the file, off).
class GbConsole final : public Console {
 public:
  static constexpr int kOutputHz = 48000;

  explicit GbConsole(bool color = false);

  const SystemInfo& system() const override;
  bool load(const u8* data, size_t size, std::string& error) override;
  bool loaded() const override { return loaded_; }
  void reset() override;
  void run_frame() override;
  double frame_rate() const override { return 4194304.0 / 70224.0; }
  VideoFrame video() const override;
  int audio_sample_rate() const override { return kOutputHz; }
  size_t drain_audio(s16* dst, size_t max_frames) override { return resampler_.read(dst, max_frames); }
  void set_audio_rate_scale(double scale) override { resampler_.set_rate_scale(scale); }
  std::vector<PortDesc> ports() const override;
  void set_input(int port, const InputState& state) override;
  void save_state(std::vector<u8>& out) override;
  bool load_state(const std::vector<u8>& in) override;
  // "wram" (8 KiB at $C000), "hram" (127 bytes at $FF80), "sram" (the
  // cartridge's RAM; persistent as "<game>.sav" with a battery, with the
  // clock's 48 bytes after it on MBC3 clock carts).
  // Whole memories (wram, vram, oam, hram, io, sram), and what the CPU sees
  // through its banked windows now (wram_d000, sram_a000: cheats write there;
  // their `data` moves as the game switches banks, so ask again each frame).
  // Single banks are mapped above the CPU's 64 KB, as GameShark codes name
  // them: $80-$8F + A000 for cartridge RAM, $91-$97 + D000 for work RAM.
  std::vector<MemoryRegion> memory_regions() override;
  bool set_read_patches(const std::vector<ReadPatch>& patches) override {
    gb_->set_read_patches(patches);
    return true;
  }
  std::vector<OptionDesc> options() const override;
  bool set_option(const std::string& id, int choice) override;
  void set_firmware_dir(const std::string& dir) override { firmware_dir_ = dir; }
  void set_clock_time(s64 local_seconds) override {
    clock_time_ = local_seconds;
    fixed_clock_ = true;
  }
  void clear_clock_time() override { fixed_clock_ = false; }

  GameBoy& gameboy() { return *gb_; }

 private:
  bool restore(const std::vector<u8>& in);
  void render();

  std::unique_ptr<GameBoy> gb_;
  bool loaded_ = false;
  u32 rom_hash_ = 0;
  int palette_ = 0;     // 0 green, 1 grey, 2 Pocket
  int ghosting_ = 0;    // 0 off, 1 simple, 2 realistic
  int boot_choice_ = 0; // 0 skip, 1 run the boot ROM if present
  int correction_ = 1;  // colour correction: 0 raw, 1 as the screen showed them
  int colorize_ = 0;    // DMG games on CGB hardware with cgb_boot.bin's palettes
  int sound_ = 0;       // 0 clean, 1 as the hardware's DACs (clicks)
  bool color_ = false;  // the "gbc" system
  std::vector<u8> read_firmware(const char* name) const;
  std::string firmware_dir_;
  s64 clock_time_ = 0;
  bool fixed_clock_ = false;
  std::array<u32, 160 * 144> picture_{};
  std::array<u32, 160 * 144> previous_{};  // the last frame's colours as drawn (not blended), for ghosting
  StereoResampler resampler_;
  // $FF00-$FF7F and $FFFF as the CPU would read them, taken after each frame
  // (the registers live all over the core): achievements look at some.
  std::array<u8, 0x81> io_view_{};
};

}  // namespace emu::gb
