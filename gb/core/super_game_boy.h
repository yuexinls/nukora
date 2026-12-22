// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "gb/core/gameboy.h"
#include "gb/core/icd2.h"
#include "snes/core/cart_device.h"
#include "snes/core/snes.h"

namespace emu::gb {

// The whole Super Game Boy: a SNES (Nukora's own SNES core) running the
// cartridge's program from the player's dump, and the Game Boy in it behind
// the ICD2. The program does everything a real one does: its start, menus,
// borders and palettes, the packets, sound effects, and code a game sends to the SNES.
// (gb/core/sgb.h does the main part of that work without a dump.)
class SuperGameBoy final : private snes::CartDevice {
 public:
  static constexpr size_t kBootSize = 256;

  // `second`: a Super Game Boy 2, whose Game Boy has a crystal of its own
  // (the first divides the SNES's clock). `game` stays the caller's: its
  // model must be Sgb or Sgb2, its boot ROM set, its cartridge loaded.
  bool load(std::vector<u8> program, GameBoy& game, bool second, std::string& error);

  void reset();  // the SNES's reset button
  void run_frame();  // one of the SNES's
  // A player's SNES buttons (JOY1's bits), 0 or 1.
  void set_pad(int player, u16 buttons) { snes_.cpu().pad(player).buttons = buttons; }

  snes::Snes& snes() { return snes_; }
  Icd2& icd2() { return icd_; }

  void serialize(Archive& ar);  // (the Game Boy too)

  // What a Super Game Boy program looks like: 1 or 2 by its title, 0 if it is not one.
  static int identify(const std::vector<u8>& rom);

 private:
  void power() override;
  void reset(u64 master_clock) override;
  void run_until(u64 master_clock) override;
  u8 read(u16 addr, u8 open_bus) override { return icd_.read(addr, open_bus); }
  void write(u16 addr, u8 data) override;

  snes::Snes snes_;
  Icd2 icd_;
  GameBoy* gb_ = nullptr;
  bool second_ = false;
  u64 clock_ = 0;  // the master clock the Game Boy has reached
  u64 part_ = 0;   // towards its next M-cycle, in 1/2953125 master clocks
  u64 ahead_ = 0;  // M-cycles it ran beyond that (it stops between instructions)
};

}  // namespace emu::gb
