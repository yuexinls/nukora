// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.
#pragma once
#include <array>

#include "common/archive.h"
#include "common/types.h"

namespace emu::gb {

// The ICD2: the chip in a Super Game Boy cartridge between the Game Boy and
// the SNES. To the Game Boy it is the joypad port and the LCD's data lines;
// to the SNES a few registers at $6000-$7FFF:
//   $6000 r  the LCD's row of tiles now (bits 3-7) and the buffer it goes to (0-1)
//   $6001 w  which of the 4 buffers $7800 reads (from its start)
//   $6002 r  bit 0: a packet has arrived (until $7000 is read)
//   $6003 w  bit 7: the Game Boy runs (0: held in reset); bits 4-5: players; bits 0-1: its clock
//   $6004-7 w the four players' buttons (0 = pressed)
//   $600F r  $21, the chip
//   $7000-F r the packet
//   $7800 r  the buffer's bytes in turn: 20 tiles of 16 bytes
// What a packet means is up to the program on the SNES.
class Icd2 {
 public:
  void power();

  // The Game Boy's side
  void write_p1(u8 lines);  // P1 bits 4 and 5
  u8 read_p1(u8 lines) const;  // its low nibble
  void lcd_line(int y, const u16* shades);  // a line of the picture went out (160 shades)

  // The SNES's side
  u8 read(u16 addr, u8 open_bus);
  // True when the write holds the Game Boy in reset or lets it go: power-cycle it.
  bool write(u16 addr, u8 data);
  bool running() const { return control_ & 0x80; }
  // The Game Boy's clock is the chip's input divided by this.
  int divider() const {
    static constexpr int kDividers[4] = {4, 5, 7, 9};
    return kDividers[control_ & 3];
  }
  u64 packets() const { return packets_; }  // (tests)

  void serialize(Archive& ar);

 private:
  u8 control_ = 0;
  std::array<u8, 4> buttons_{};
  // Packets
  std::array<u8, 16> incoming_{}, packet_{};
  u8 bits_ = 0;
  u8 lines_ = 0x30;
  bool receiving_ = false, ready_ = false, arrived_ = false;
  u8 player_ = 0;
  // The LCD's data: 4 buffers of a row of tiles
  std::array<u8, 4 * 512> tiles_{};
  u8 write_buffer_ = 0, read_buffer_ = 0;
  u8 row_ = 0;  // LCD line, 0-144
  u16 read_at_ = 0;
  u64 packets_ = 0;
};

}  // namespace emu::gb
