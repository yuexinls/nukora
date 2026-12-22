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

// The Super Game Boy's side of a game made for it: the SNES cartridge that
// holds a Game Boy, seen from the Game Boy.
//
// A game talks to it through the joypad register: pulses on P14 and P15 send
// packets of 16 bytes (a command is 1 to 7 of them). Commands set four
// palettes of four 15-bit colours, which of them each 8x8 cell of the screen
// uses (attributes), the border around the screen, a mask over the screen,
// and how many players' controllers can be read. Larger data (_TRN) goes
// through the screen itself: the game draws 4 KiB of data as tiles and the
// Super Game Boy reads the picture.
//
// This does the work of the cartridge's own program (its "system software"),
// so games have their colours, borders and players without a copy of it. What
// is only in that program is not here: its sound effects and music (SOUND,
// SOU_TRN), its built-in borders and menu, and programs a game sends to the
// SNES (DATA_SND, JUMP: Space Invaders' arcade mode).
class Sgb {
 public:
  static constexpr int kWidth = 256, kHeight = 224;  // the SNES's picture
  static constexpr int kScreenX = 48, kScreenY = 40;  // the Game Boy's in it

  // `speaks`: the cartridge's header says it is made for the Super Game Boy
  // ($0146 = $03 and $014B = $33); otherwise its packets are ignored.
  void reset(bool speaks);

  // A write to P1 (its bits 4 and 5).
  void write(u8 value);
  // P1's low nibble with neither group selected: $F for the first player, $E, $D, $C.
  u8 id_lines() const { return u8(0x0F - player_); }
  int player() const { return player_; }    // whose buttons P1 shows
  int players() const { return player_mask_ == 3 ? 4 : player_mask_ == 1 ? 2 : 1; }

  // The Game Boy finished a frame (160 x 144 shades 0-3 after BGP and the
  // like; the LCD off: all 0).
  void frame(const u16* shades, bool lcd_on);
  // The whole picture (0x00RRGGBB), kWidth x kHeight.
  void compose(u32* out) const;

  bool has_border() const { return border_ready_; }
  u16 palette_color(int palette, int index) const { return index ? palettes_[size_t(palette)][size_t(index)] : palettes_[0][0]; }
  u8 attribute(int x, int y) const { return attr_[size_t(y * 20 + x)]; }  // a cell's palette
  int mask() const { return mask_; }

  void serialize(Archive& ar);

 private:
  void command();
  void set_attr(int x, int y, int palette) {
    if (x >= 0 && x < 20 && y >= 0 && y < 18) attr_[size_t(y * 20 + x)] = u8(palette & 3);
  }
  void attr_blk();
  void attr_lin();
  void attr_div();
  void attr_chr();
  void use_attr_file(int file);
  void set_palettes(int a, int b);
  void transfer();  // the finished 4 KiB, by `transfer_`
  u16 word(int at) const { return u16(data_[size_t(at)] | data_[size_t(at) + 1] << 8); }

  // Packets
  std::array<u8, 7 * 16> data_{};  // the command being received (packets one after another)
  u16 bits_ = 0;                   // bits of the current packet so far
  u8 packet_ = 0, packets_ = 0;    // the packet being received, and how many the command has
  u8 lines_ = 0x30;                // P14, P15 as last written
  bool speaks_ = false;
  bool receiving_ = false;         // between a reset pulse and the stop bit
  bool ready_ = false;             // both lines have been high since the last bit
  // Players
  // MLT_REQ's value: the next player is (player + 1) & mask. (2 is no use to a
  // game, but this is what it does: SameSuite command_mlt_req.)
  u8 player_mask_ = 0, player_ = 0;
  // The picture
  u8 mask_ = 0;                    // 0 none, 1 frozen, 2 black, 3 colour 0
  std::array<std::array<u16, 4>, 4> palettes_{};
  std::array<u8, 20 * 18> attr_{};
  std::array<u16, 512 * 4> system_palettes_{};
  std::array<u8, 45 * 90> attr_files_{};
  std::array<u8, 160 * 144> screen_{};  // shown now: shades (kept while frozen)
  // A transfer through the screen
  u8 transfer_ = 0;                // the command waiting for its picture (0: none)
  u8 transfer_arg_ = 0;
  u8 transfer_frames_ = 0;         // frames until it is read
  std::array<u8, 0x1000> picture_data_{};
  // The border: as shown, and as being received (shown after PCT_TRN).
  std::array<u8, 256 * 32> tiles_{}, next_tiles_{};
  std::array<u16, 32 * 32> map_{}, next_map_{};
  std::array<u16, 4 * 16> border_palettes_{}, next_palettes_{};
  bool border_ready_ = false, border_next_ = false;
  u8 fade_ = 0;                    // frames into the change of borders (the old one out, the new one in)
};

}  // namespace emu::gb
