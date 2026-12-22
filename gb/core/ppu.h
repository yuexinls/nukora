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

// The DMG's picture processing unit, dot by dot (4 dots per M-cycle).
//
// A line is 456 dots: OAM scan (mode 2, 80 dots: up to 10 sprites on the
// line, in OAM order), drawing (mode 3: 172 dots and more), H-blank (mode 0)
// for the rest; lines 144-153 are V-blank (mode 1). Drawing is the hardware's
// pixel FIFO: a fetcher reads a tile's number, then its two bytes of pixels
// (2 dots each), and pushes 8 pixels when the FIFO is empty; one pixel leaves
// the FIFO per dot. The first fetch of a line is thrown away (6 dots), SCX's
// low 3 bits are discarded one pixel a dot, the window restarts the fetcher,
// and each sprite stops the pixels while the fetcher finishes its tile and
// then fetches the sprite (6 dots). So mode 3's length, and what a mid-line
// register write changes, come out as on hardware.
//
// The STAT interrupt is one line: the OR of its enabled sources (LY = LYC,
// mode 0, mode 1, mode 2); it requests the interrupt only when it rises.
//
// The Game Boy Color (M32): 16 KiB of VRAM in two banks (bank 1 holds each
// map entry's attributes: palette, tile bank, flips, priority), 8 background
// and 8 sprite palettes of 4 15-bit colours, and other priority rules (LCDC
// bit 0 becomes "BG over sprites", sprites overlap in OAM order unless OPRI
// says X order). In the compatibility mode a DMG game gets on a Color, the
// DMG palettes BGP/OBP0/OBP1 pick colours from palette RAM (set by the boot ROM).
class Ppu {
 public:
  static constexpr int kWidth = 160, kHeight = 144;

  enum Irq : u8 { IrqVBlank = 0x01, IrqStat = 0x02 };

  // The DMG boot ROM's hand-over: LCD on, at the start of V-blank's end
  // (LY 0, the line counter as the boot ROM leaves it).
  void reset(bool post_boot);
  // Colour hardware (palette RAM, 2 VRAM banks) and its full mode (attributes,
  // CGB priorities); hardware without the mode is the DMG compatibility mode.
  void set_cgb(bool hardware, bool mode) { cgb_hw_ = hardware, cgb_mode_ = mode && hardware; }
  bool cgb_hardware() const { return cgb_hw_; }
  bool cgb_mode() const { return cgb_mode_; }
  void set_cgb_mode(bool mode) {  // (KEY0, written by the boot ROM)
    cgb_mode_ = mode && cgb_hw_;
    if (!cgb_mode_) opri_ = 1, vram_bank_ = 0;
  }
  // The palettes the CGB boot ROM gives a DMG game (with its indexes as left).
  void compat_palettes(const u16 (&bg)[4], const u16 (&obj0)[4], const u16 (&obj1)[4]);

  // One M-cycle: 4 dots (2 in the CGB's double speed). Returns the
  // interrupts requested (Irq bits).
  u8 tick(int dots = 4);
  // True once each time a visible line's drawing ends (H-blank begins): the
  // CGB's H-blank DMA moves its next 16 bytes then.
  // STAT shows H-blank on a visible line (an H-blank DMA started then copies a block at once).
  bool in_hblank() const { return (lcdc_ & 0x80) && ly_ < 144 && mode_ == 0; }
  bool take_hblank() {
    const bool h = hblank_event_;
    hblank_event_ = false;
    return h;
  }

  u8 read(u16 addr) const;      // $FF40-$FF4B (not $FF46)
  // Returns the interrupts the write requests at once (Irq bits): switching
  // the LCD on can raise LY = LYC; the DMG's STAT write bug.
  u8 write(u16 addr, u8 value);

  // The CPU's view: blocked (reads $FF, writes ignored) while the PPU uses them.
  u8 cpu_read_vram(u16 addr) const { return vram_blocked() ? 0xFF : vram_[bank_offset() + (addr & 0x1FFF)]; }
  void cpu_write_vram(u16 addr, u8 v) {
    if (!((lcdc_ & 0x80) && mode_ == 3)) vram_[bank_offset() + (addr & 0x1FFF)] = v;  // (writes lock later than reads)
  }
  // The VRAM byte at $8000-$9FFF in the bank the CPU sees (DMA sources), and HDMA's writes.
  u8 vram_at(u16 addr) const { return vram_[bank_offset() + (addr & 0x1FFF)]; }
  void hdma_write(u16 addr, u8 v) { vram_[bank_offset() + (addr & 0x1FFF)] = v; }
  u8 cpu_read_oam(u16 addr) const { return oam_blocked() ? 0xFF : oam_[addr & 0xFF]; }
  // Writes reach OAM during the line's first M-cycle and between the scan's
  // end (dot 80) and drawing (dot 84), when reads are already locked
  // (lcdon_write_timing-GS).
  void cpu_write_oam(u16 addr, u8 v) {
    const bool scanning = oam_lock_ && dot_ >= 4 && dot_ < 80;
    if (!((lcdc_ & 0x80) && (mode_ == 3 || scanning))) oam_[addr & 0xFF] = v;
  }
  // OAM DMA and debuggers: no blocking.
  u8* vram() { return vram_.data(); }
  u8* oam() { return oam_.data(); }

  // The last finished frame. DMG hardware: 2-bit shades (0 = lightest) after
  // the palettes. Colour hardware: $8000 | the 15-bit colour (red in bits
  // 0-4). While the LCD is off (and for the first frame after it is switched
  // on, which the LCD does not show) it is blank (white).
  const u16* frame() const { return frame_.data(); }
  u64 frames() const { return frame_count_; }  // finished frames (V-blank starts, or LCD-off frames)
  // The line being worked on, and its pixels so far (what goes to the LCD).
  int line() const { return ly_; }
  const u16* line_pixels() const { return &back_[size_t(ly_ < 144 ? ly_ : 0) * 160]; }
  bool lcd_on() const { return lcdc_ & 0x80; }
  // (debugging, tests) the last drawing period's length in dots, from mode 3's
  // start to the last pixel.
  int last_mode3_dots() const { return last_mode3_dots_; }

  void serialize(Archive& ar);

 private:
  struct Sprite {  // (all u8: no padding)
    u8 y, x, tile, attr, index, fetched;
  };
  struct Pixel {
    u8 color;     // 0-3 before the palette
    u8 palette;   // BG: CGB palette 0-7; sprites: DMG 0/1 (OBP0/OBP1), CGB 0-7
    u8 priority;  // BG: CGB attribute bit 7; sprites: 1 = behind BG colours 1-3
    u8 index;     // sprites: OAM index (CGB: the lower one wins)
  };

  bool vram_blocked() const { return (lcdc_ & 0x80) && (mode_ == 3 || vram_lock_); }
  bool oam_blocked() const { return (lcdc_ & 0x80) && (mode_ == 3 || oam_lock_); }

  void dot();
  void start_line();
  void oam_scan_step();
  void start_mode3();
  void mode3_dot();
  void fetcher_step();
  void fetch_sprite_step();
  void output_pixel();
  void end_line();
  u16 mix(const Pixel& bg, const Pixel& obj) const;
  u16 color(const std::array<u8, 64>& ram, int palette, int index) const;
  void update_stat_line();

  u8 tile_byte(u8 tile, int row, bool high, bool use_8000, int bank) const;
  size_t bank_offset() const { return cgb_mode_ ? size_t(vram_bank_) * 0x2000 : 0; }
  u16 white() const { return cgb_hw_ ? u16(0xFFFF) : u16(0); }

  std::array<u8, 0x4000> vram_{};
  std::array<u8, 0xA0> oam_{};
  std::array<u16, kWidth * kHeight> frame_{};
  std::array<u16, kWidth * kHeight> back_{};  // (the frame being drawn)
  // CGB
  bool cgb_hw_ = false, cgb_mode_ = false;
  u8 vram_bank_ = 0;
  u8 bcps_ = 0, ocps_ = 0;  // palette index (0-63) + auto-increment (bit 7)
  u8 opri_ = 0;             // bit 0: 1 = sprites overlap in X order (DMG), 0 = OAM order
  std::array<u8, 64> bg_pal_{}, obj_pal_{};
  bool hblank_event_ = false;
  u8 fetch_attr_ = 0;

  u8 lcdc_ = 0, stat_ = 0, scy_ = 0, scx_ = 0, lyc_ = 0, bgp_ = 0xFC, obp0_ = 0xFF, obp1_ = 0xFF, wy_ = 0, wx_ = 0;
  u8 ly_ = 0;        // the line being worked on
  u8 ly_reg_ = 0;    // what LY reads (line 153 reads 0 after its first M-cycle)
  u8 mode_ = 0;      // what STAT reports
  bool lyc_flag_ = false;
  bool stat_line_ = false;  // the OR of the enabled sources, last dot
  u8 irq_ = 0;       // requested during this tick
  bool irq_pending_ = false;  // a STAT write requested the interrupt
  bool oam_free_ = false;  // (unused)
  bool oam_lock_ = false;   // the OAM scan has OAM (from dot 0, before STAT shows mode 2)
  bool vram_lock_ = false;  // drawing has VRAM (from dot 80, before STAT shows mode 3)
  bool first_line_ = false;
  bool skip_frame_ = false;  // the first frame after LCD on is not shown
  u16 dot_ = 0;      // 0-455 within the line
  u64 frame_count_ = 0;

  // Window
  bool wy_hit_ = false;      // LY = WY happened this frame
  bool window_active_ = false;
  bool window_drawn_ = false;  // this line drew window pixels
  u8 window_line_ = 0;

  // OAM scan
  std::array<Sprite, 10> sprites_{};
  u8 sprite_count_ = 0;

  // Mode 3
  std::array<Pixel, 8> bg_fifo_{};
  u8 bg_size_ = 0, bg_head_ = 0;
  std::array<Pixel, 8> obj_fifo_{};  // obj_fifo_[i] mixes with the i-th next pixel
  u8 lx_ = 0;        // the next pixel's x on the screen
  u8 discard_ = 0;   // SCX & 7 pixels to drop at the line start
  bool drawing_ = false;  // mode 3's pipeline runs (until the 160th pixel; STAT shows mode 0 3 dots earlier)
  u16 mode3_start_dot_ = 0, last_mode3_dots_ = 0;  // (not saved: debugging)
  u8 fetch_step_ = 0;  // 0-1 tile, 2-3 low, 4-5 high, 6 push
  u8 fetch_x_ = 0;     // tile column
  u8 fetch_tile_ = 0, fetch_low_ = 0, fetch_high_ = 0;
  bool fetch_window_ = false;
  u8 initial_delay_ = 0;  // the thrown-away first fetch
  u8 sprite_step_ = 0;    // > 0: fetching sprite sprite_index_ (dots left)
  u8 sprite_index_ = 0;
  bool sprite_wait_ = false;  // a sprite is due
  s16 last_sprite_column_ = -1;  // the tile column whose wait was paid
  bool latency_stop_ = false;  // a sprite stop at the first pixel has added the pixel latency
  u8 pad2_ = 0;
};

}  // namespace emu::gb
