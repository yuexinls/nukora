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
  snes_resampler_.configure(snes::Snes::sample_rate(), kOutputHz);
}

const SystemInfo& GbConsole::system() const {
  static const SystemInfo gb{"gb", "Game Boy", {"gb"}, 1.0, Screen::Lcd};
  static const SystemInfo gb_colorized{"gb", "Game Boy", {"gb"}, 1.0, Screen::LcdColor};
  static const SystemInfo gbc{"gbc", "Game Boy Color", {"gbc"}, 1.0, Screen::LcdColor};
  // (On a TV through the SNES: its pixels.)
  static const SystemInfo gb_tv{"gb", "Game Boy", {"gb"}, 8.0 / 7.0};
  static const SystemInfo gbc_tv{"gbc", "Game Boy Color", {"gbc"}, 8.0 / 7.0};
  if (super_now_) return color_ ? gbc_tv : gb_tv;
  return color_ ? gbc : loaded_ && gb_->model() == GameBoy::Model::Cgb ? gb_colorized : gb;
}

u32 GbConsole::lightest(int palette) { return kPalettes[palette >= 0 && palette < 3 ? palette : 0][0]; }

std::vector<u8> GbConsole::read_firmware(const std::string& name) const {
  auto utf8 = [](const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); };
  std::ifstream f(utf8(firmware_dir_) / name, std::ios::binary);
  if (!f) return {};
  return std::vector<u8>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

const std::vector<std::string>& GbConsole::program_names(int model) {
  static const std::vector<std::string> first{"sgb1.rom", "sgb1.sfc", "sgb.rom", "sgb.sfc", "sgb1.program.rom"};
  static const std::vector<std::string> second{"sgb2.rom", "sgb2.sfc", "sgb2.program.rom"};
  return model == 2 ? second : first;
}

const std::vector<std::string>& GbConsole::super_boot_names(int model) {
  static const std::vector<std::string> first{"sgb_boot.bin", "sgb1_boot.bin", "GB_sgb.bin", "sgb1.boot.rom"};
  static const std::vector<std::string> second{"sgb2_boot.bin", "GB_sgb2.bin", "sgb2.boot.rom"};
  return model == 2 ? second : first;
}

bool GbConsole::super_files_found(const std::string& firmware_dir, int model) {
  GbConsole c;
  c.set_firmware_dir(firmware_dir);
  return !c.read_super_boot(model).empty() && !c.read_super_program(model).empty();
}

std::vector<u8> GbConsole::read_super_program(int model) const {
  for (const std::string& name : program_names(model))
    if (std::vector<u8> rom = read_firmware(name); SuperGameBoy::identify(rom) == model) return rom;
  return {};
}

std::vector<u8> GbConsole::read_super_boot(int model) const {
  for (const std::string& name : super_boot_names(model))
    if (std::vector<u8> boot = read_firmware(name); boot.size() == SuperGameBoy::kBootSize) return boot;
  return {};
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
  // Made for the Super Game Boy, and the player wants it: that.
  const bool made_for_it = size > 0x14B && rom[0x146] == 0x03 && rom[0x14B] == 0x33;
  const bool wanted = super_ != 0 && size > 0x14B && rom[0x143] != 0xC0 && (!color_ || (super_dual_ != 0 && made_for_it));
  // The real program, if its files are there.
  std::vector<u8> program;
  if (wanted && super_program_ != 0 && (made_for_it || super_all_ != 0)) {
    boot = read_super_boot(super_);
    if (!boot.empty()) program = read_super_program(super_);
    if (program.empty()) boot.clear();
    if (program.empty() && super_program_ == 2) {
      const std::string n = super_ == 2 ? "2" : "1";
      error = "this needs the Super Game Boy" + std::string(super_ == 2 ? " 2" : "") + "'s program and boot ROM: put sgb" + n +
              ".rom and " + (super_ == 2 ? "sgb2_boot.bin" : "sgb_boot.bin") + " in " +
              (firmware_dir_.empty() ? std::string("the firmware folder") : firmware_dir_);
      return false;
    }
  }
  const bool full = !program.empty();
  const bool super = wanted && (made_for_it || full);
  if (super) cgb = false;
  if (!color_ && colorize_ && !super) {
    boot = read_firmware("cgb_boot.bin");
    if (boot.size() == 0x900) cgb = true;
    else boot.clear();
  }
  if (boot.empty() && boot_choice_ == 1 && !super) boot = read_firmware(cgb ? "cgb_boot.bin" : "dmg_boot.bin");
  using Model = GameBoy::Model;
  fresh->set_model(super ? (super_ == 2 ? Model::Sgb2 : Model::Sgb) : cgb ? Model::Cgb : Model::Dmg);
  if (!boot.empty()) fresh->set_boot_rom(boot);
  std::unique_ptr<SuperGameBoy> machine;
  if (full) {
    machine = std::make_unique<SuperGameBoy>();
    fresh->attach(&machine->icd2());
  }
  if (!fresh->load(rom, error)) return false;
  if (full && !machine->load(std::move(program), *fresh, super_ == 2, error)) return false;
  // The battery file's clock footer counts in UTC seconds (as other emulators'
  // .sav files do); a recording gives a fixed time instead.
  fresh->cartridge().set_host_time(fixed_clock_ ? clock_time_ : s64(std::time(nullptr)));
  fresh->apu().set_clean_output(sound_ == 0);
  full_ = std::move(machine);  // (the old one goes before the Game Boy it used)
  gb_ = std::move(fresh);
  rom_hash_ = crc32(rom);
  loaded_ = true;
  super_now_ = super;
  super_picture_.assign(super && !full ? size_t(Sgb::kWidth) * Sgb::kHeight : 0, 0u);
  picture_.fill(cgb ? 0xFFFFFF : kPalettes[palette_][0]);
  previous_ = picture_;
  resampler_.configure(Apu::kSampleRate * (clock_hz() / 4194304.0), kOutputHz);
  resampler_.clear();
  snes_resampler_.clear();
  return true;
}

void GbConsole::reset() {
  // The Game Boy has no reset button: power-cycle (the battery RAM and the
  // clock live on).
  if (!loaded_) return;
  if (full_) full_->reset();  // (the SNES has one)
  else gb_->power_on();
}

void GbConsole::run_frame() {
  if (!loaded_) return;
  gb_->cartridge().sync_save();  // (a .sav the frontend just loaded: take in its clock)
  if (full_) full_->run_frame();
  else gb_->run_frame();
  for (u16 i = 0; i < 0x80; ++i) io_view_[i] = gb_->peek(u16(0xFF00 + i));
  io_view_[0x80] = gb_->peek(0xFFFF);
  render();
  std::vector<s16>& s = gb_->apu().samples();
  resampler_.push(s.data(), s.size() / 2);
  s.clear();
  if (full_) {
    const std::vector<s16>& snes = full_->snes().audio();
    snes_resampler_.push(snes.data(), snes.size() / 2);
  }
}

double GbConsole::frame_rate() const {
  if (full_) return snes::Cpu::master_clock_hz(snes::Region::Ntsc) / (1364.0 * 262 - 2);  // (the SNES's)
  return clock_hz() / 70224.0;
}

// In a real Super Game Boy the Game Boy's sound joins the SNES's at the
// cartridge's audio pins. The two streams stay within a few samples of each
// other; should the program run the Game Boy at another speed, the SNES's leads.
size_t GbConsole::drain_audio(s16* dst, size_t max_frames) {
  if (!full_) return resampler_.read(dst, max_frames);
  constexpr size_t kSlack = 1024;
  const size_t snes = snes_resampler_.available(), gb = resampler_.available();
  size_t n = std::min(max_frames, snes);
  if (gb < n && snes - gb <= kSlack) n = gb;
  snes_resampler_.read(dst, n);
  std::vector<s16> own(2 * n);
  const size_t got = resampler_.read(own.data(), n);
  for (size_t i = 0; i < 2 * got; ++i) dst[i] = s16(std::clamp(int(dst[i]) + own[i], -32768, 32767));
  while (resampler_.available() > snes_resampler_.available() + kSlack) {
    own.resize(2 * 64);
    resampler_.read(own.data(), 64);
  }
  return n;
}

void GbConsole::render() {
  if (full_) return;  // (the SNES's picture)
  if (super_now_) {  // (a TV: no LCD palette, no ghosting)
    gb_->sgb().compose(super_picture_.data());
    return;
  }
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

VideoFrame GbConsole::video() const {
  if (full_) {
    const snes::Ppu& p = full_->snes().ppu();
    return {p.frame(), p.frame_width(), p.frame_height(), p.frame_width(), 256, p.frame_lines()};
  }
  if (super_now_) return {super_picture_.data(), Sgb::kWidth, Sgb::kHeight, Sgb::kWidth, Sgb::kWidth, Sgb::kHeight};
  return {picture_.data(), 160, 144, 160, 160, 144};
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
  if (full_) {  // SNES controllers: in GameBoy::Button order as far as it goes, then the SNES's own
    DeviceDesc snes = pad;
    snes.id = "sgb_pad";
    snes.name = "SNES controller";
    snes.inputs.push_back({"X", false, {Role::X}});
    snes.inputs.push_back({"Y", false, {Role::Y}});
    snes.inputs.push_back({"L", false, {Role::L, Role::L2}});
    snes.inputs.push_back({"R", false, {Role::R, Role::R2}});
    return {{"Player 1", {snes}}, {"Player 2", {snes}}};
  }
  if (super_now_) return {{"Player 1", {pad}}, {"Player 2", {pad}}, {"Player 3", {pad}}, {"Player 4", {pad}}};
  return {{"Controls", {pad}}};
}

void GbConsole::set_input(int port, const InputState& state) {
  if (port < 0 || port >= (full_ ? 2 : super_now_ ? 4 : 1) || !loaded_) return;
  u8 mask = 0;
  for (int i = 0; i < 8; ++i)
    if (state.button(i)) mask |= u8(1 << i);
  // (The D-pad cannot press opposite directions at once; some games misbehave if it does.)
  if ((mask & GameBoy::Left) && (mask & GameBoy::Right)) mask &= u8(~(GameBoy::Left | GameBoy::Right));
  if ((mask & GameBoy::Up) && (mask & GameBoy::Down)) mask &= u8(~(GameBoy::Up | GameBoy::Down));
  if (full_) {
    static constexpr u16 kBits[12] = {0x0100, 0x0200, 0x0800, 0x0400, 0x0080, 0x8000,   // Right Left Up Down A B
                                      0x2000, 0x1000, 0x0040, 0x4000, 0x0020, 0x0010};  // Select Start X Y L R
    u16 buttons = 0;
    for (int i = 0; i < 12; ++i)
      if (i < 8 ? ((mask >> i) & 1) != 0 : state.button(i)) buttons |= kBits[i];
    full_->set_pad(port, buttons);
    return;
  }
  gb_->set_buttons(port, mask);
}

void GbConsole::save_state(std::vector<u8>& out) {
  out.clear();
  if (!loaded_) return;
  Archive ar(out, Archive::Mode::Save);
  u32 magic = kStateMagic, version = kStateVersion, hash = rom_hash_;
  u8 model = machine_id();
  ar.io(magic);
  ar.io(version);
  ar.io(hash);
  ar.io(model);
  if (full_) full_->serialize(ar);
  else gb_->serialize(ar);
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
  if (!ar.ok() || magic != kStateMagic || version != kStateVersion || hash != rom_hash_ || model != machine_id())
    return false;
  if (full_) full_->serialize(ar);
  else gb_->serialize(ar);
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
    snes_resampler_.clear();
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
      {"super_game_boy", "Super Game Boy (games made for it)", {"Off", "Super Game Boy", "Super Game Boy 2"}, super_, true},
      {"super_dual", "Super Game Boy for Color games that support both", {"Off (play them on the Color)", "On"}, super_dual_, true},
      // (For the game running it tells which it is, so that a recording asks for the same one.)
      {"super_program", "Super Game Boy program",
       {"Nukora's own version", "The cartridge's, if sgb1.rom / sgb2.rom and its boot ROM are in the firmware folder",
        "Only the cartridge's"},
       loaded_ ? (full_ ? 2 : 0) : super_program_, true},
      {"super_all", "Every Game Boy game in the Super Game Boy (with the cartridge's program)", {"Off", "On"}, super_all_, true},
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
  if (id == "super_game_boy" && choice >= 0 && choice <= 2) {
    super_ = choice;
    return true;
  }
  if (id == "super_dual" && (choice == 0 || choice == 1)) {
    super_dual_ = choice;
    return true;
  }
  if (id == "super_program" && choice >= 0 && choice <= 2) {
    super_program_ = choice;
    return true;
  }
  if (id == "super_all" && (choice == 0 || choice == 1)) {
    super_all_ = choice;
    return true;
  }
  if (id == "colorize" && (choice == 0 || choice == 1)) {
    colorize_ = choice;
    return true;
  }
  return false;
}

}  // namespace emu::gb
