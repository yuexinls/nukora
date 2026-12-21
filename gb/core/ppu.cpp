// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "gb/core/ppu.h"

namespace emu::gb {

namespace {
constexpr int kLineDots = 456;
// A line starts (LY changes) at dot 0, but STAT keeps showing mode 0 for one
// M-cycle: mode 2 shows from dot 4, the OAM scan takes 80 dots from there, and
// mode 3 begins at 84. The mode-2 interrupt source is up from dot 0 (mooneye's
// intr_2_* tests measure from it).
constexpr int kMode2Visible = 4;
constexpr int kMode3Start = kMode2Visible + 80;
constexpr int kFirstFetchDots = 6;  // the line's first fetch, thrown away
constexpr int kSpriteFetchDots = 6;
// Pixels reach the LCD 3 dots after the FIFO's own timing says (the best fit
// for mealybug-tearoom's mid-line writes). The mode-0 interrupt rises as the
// last pixel leaves the FIFO; STAT shows mode 0 with the last pixel drawn
// (intr_2_mode0_timing, intr_2_0_timing, the lcdon_timing table).
constexpr int kPixelLatency = 3;
// Switching the LCD on: line 0 starts at dot 7 (so it is 449 dots long; the
// test says "the PPU is late by 2 T-cycles") and has no OAM scan: STAT shows
// mode 0, and OAM stays open, until drawing starts as on any line
// (lcdon_timing-GS's whole table of LY, STAT, OAM and VRAM reads).
constexpr int kLcdOnDot = 7;
constexpr int kFirstLineMode3 = kMode3Start;
// VRAM is locked from dot 80 (4 dots before STAT shows mode 3); OAM from the
// line's dot 0 (4 dots before STAT shows mode 2) until mode 0.
constexpr int kVramLockDot = 80;
}  // namespace

void Ppu::reset(bool post_boot) {
  vram_.fill(0);
  oam_.fill(0);
  frame_.fill(white());
  back_.fill(white());
  vram_bank_ = 0;
  bcps_ = ocps_ = 0;
  opri_ = cgb_mode_ ? 0 : 1;
  bg_pal_.fill(0xFF);  // (white until a game sets them)
  obj_pal_.fill(0xFF);
  hblank_event_ = false;
  fetch_attr_ = 0;
  lcdc_ = stat_ = scy_ = scx_ = lyc_ = wy_ = wx_ = 0;
  bgp_ = 0xFC;
  obp0_ = obp1_ = 0xFF;
  ly_ = ly_reg_ = 0;
  mode_ = 0;
  lyc_flag_ = stat_line_ = false;
  irq_ = 0;
  irq_pending_ = false;
  oam_lock_ = vram_lock_ = drawing_ = false;
  oam_free_ = first_line_ = skip_frame_ = false;
  dot_ = 0;
  frame_count_ = 0;
  wy_hit_ = window_active_ = window_drawn_ = false;
  window_line_ = 0;
  sprite_count_ = 0;
  bg_size_ = bg_head_ = 0;
  lx_ = discard_ = fetch_step_ = fetch_x_ = 0;
  initial_delay_ = sprite_step_ = sprite_index_ = 0;
  sprite_wait_ = fetch_window_ = false;
  if (post_boot) {
    // The boot ROM hands over during line 153 (LY already reads 0, mode 1,
    // LY = LYC: STAT $85), its first frame not shown.
    lcdc_ = 0x91;
    ly_ = 153;
    ly_reg_ = 0;
    mode_ = 1;
    dot_ = 400;
    lyc_flag_ = true;
  }
}

void Ppu::compat_palettes(const u16 (&bg)[4], const u16 (&obj0)[4], const u16 (&obj1)[4]) {
  for (int i = 0; i < 4; ++i) {
    bg_pal_[i * 2] = u8(bg[i]), bg_pal_[i * 2 + 1] = u8(bg[i] >> 8);
    obj_pal_[i * 2] = u8(obj0[i]), obj_pal_[i * 2 + 1] = u8(obj0[i] >> 8);
    obj_pal_[8 + i * 2] = u8(obj1[i]), obj_pal_[8 + i * 2 + 1] = u8(obj1[i] >> 8);
  }
  bcps_ = 0x88;  // (where the boot ROM's auto-incrementing writes left the indexes)
  ocps_ = 0x90;
}

u8 Ppu::tick(int dots) {
  irq_ = irq_pending_ ? u8(IrqStat) : u8(0);
  irq_pending_ = false;
  if (lcdc_ & 0x80)
    for (int i = 0; i < dots; ++i) dot();
  return irq_;
}

void Ppu::dot() {
  if (ly_ < 144) {
    if (dot_ == 0) start_line();
    if (dot_ == kMode2Visible && !first_line_) mode_ = 2;
    const int mode3 = first_line_ ? kFirstLineMode3 : kMode3Start;
    if (dot_ == kVramLockDot && !first_line_) vram_lock_ = true;
    if (dot_ >= kMode2Visible && dot_ < mode3) {
      if (!first_line_) oam_scan_step();
    } else if (dot_ == mode3) {
      start_mode3();
    }
    if (drawing_) mode3_dot();
  } else if (ly_ == 144 && dot_ == 0) {
    mode_ = 1;
    irq_ |= IrqVBlank;
    if (skip_frame_) skip_frame_ = false;  // (the LCD shows nothing for the first frame)
    else frame_ = back_;
    ++frame_count_;
  } else if (ly_ == 153 && dot_ == 4) {
    ly_reg_ = 0;  // line 153 reads as 0 after its first M-cycle
  }
  update_stat_line();
  if (++dot_ == kLineDots) {
    dot_ = 0;
    end_line();
  }
}

void Ppu::start_line() {
  mode_ = 0;  // (mode 2 shows from kMode2Visible)
  oam_lock_ = !first_line_;
  if (ly_ == wy_) wy_hit_ = true;
  sprite_count_ = 0;
  window_drawn_ = false;
}

// One OAM entry every 2 dots: the first 10 on this line, in OAM order.
void Ppu::oam_scan_step() {
  if ((dot_ - kMode2Visible) & 1) return;
  const int i = (dot_ - kMode2Visible) / 2;
  if (sprite_count_ == 10) return;
  const u8 y = oam_[i * 4];
  const int height = (lcdc_ & 0x04) ? 16 : 8;
  const int row = ly_ + 16 - y;
  if (row >= 0 && row < height) {
    sprites_[sprite_count_++] = {y, oam_[i * 4 + 1], oam_[i * 4 + 2], oam_[i * 4 + 3], u8(i), 0};
  }
}

void Ppu::start_mode3() {
  mode_ = 3;
  drawing_ = true;
  vram_lock_ = false;
  oam_lock_ = false;
  bg_size_ = bg_head_ = 0;
  for (Pixel& p : obj_fifo_) p = {};
  lx_ = 0;
  mode3_start_dot_ = dot_;
  discard_ = u8(scx_ & 7);
  fetch_step_ = 0;
  fetch_x_ = 0;
  fetch_window_ = false;
  fetch_attr_ = 0;
  initial_delay_ = u8(kFirstFetchDots + kPixelLatency);
  sprite_step_ = 0;
  sprite_wait_ = false;
  for (int i = 0; i < sprite_count_; ++i) sprites_[i].fetched = 0;
  last_sprite_column_ = -1;
  latency_stop_ = false;
}

void Ppu::mode3_dot() {
  if (sprite_step_) {
    fetch_sprite_step();
    return;
  }
  if (!sprite_wait_ && (lcdc_ & 0x02)) {
    // The next sprite whose left edge has come (in OAM order among equals).
    for (int i = 0; i < sprite_count_; ++i) {
      const Sprite& s = sprites_[i];
      if (!s.fetched && s.x < 168 && int(s.x) - 8 <= int(lx_)) {
        sprite_wait_ = true;
        sprite_index_ = u8(i);
        break;
      }
    }
  }
  if (sprite_wait_ && !initial_delay_ && bg_size_ == 0) fetcher_step();  // (the push and the stop share a dot)
  if (sprite_wait_ && !initial_delay_ && bg_size_ != 0) {
    // Pixels stop for the sprite: 6 dots to fetch it, and for the first
    // sprite in a tile column the background fetcher first finishes that
    // tile: 5 - ((X + SCX) mod 8) dots more, if positive (mooneye's
    // intr_2_mode0_timing_sprites: every case of its table).
    const Sprite& s = sprites_[sprite_index_];
    const int column = (int(s.x) + (scx_ & 7)) >> 3;
    int wait = 0;
    if (column != last_sprite_column_) {
      wait = 5 - ((s.x + scx_) & 7);
      if (wait < 0) wait = 0;
      last_sprite_column_ = column;
    }
    // (A stop at the line's first pixel does not overlap the pixel latency:
    // the same table.)
    if (lx_ == 0 && !latency_stop_) {
      wait += kPixelLatency;
      latency_stop_ = true;
    }
    sprite_wait_ = false;
    sprite_step_ = u8(kSpriteFetchDots + wait);
    fetch_sprite_step();
    return;
  }
  if (sprite_wait_) {  // (the line's first fetch is not done yet)
    fetcher_step();
    return;
  }
  fetcher_step();
  output_pixel();
}

u8 Ppu::tile_byte(u8 tile, int row, bool high, bool use_8000, int bank) const {
  const int base = use_8000 ? tile * 16 : 0x1000 + s8(tile) * 16;
  return vram_[size_t(bank) * 0x2000 + size_t((base + row * 2 + (high ? 1 : 0)) & 0x1FFF)];
}

void Ppu::fetcher_step() {
  if (initial_delay_) {
    --initial_delay_;
    return;
  }
  const bool use_8000 = lcdc_ & 0x10;
  int row = fetch_window_ ? (window_line_ & 7) : ((ly_ + scy_) & 7);
  if (fetch_attr_ & 0x40) row = 7 - row;  // (CGB: Y flip)
  const int bank = (fetch_attr_ >> 3) & 1;
  switch (fetch_step_) {
    case 1: {
      int map, x, y;
      if (fetch_window_) {
        map = (lcdc_ & 0x40) ? 0x1C00 : 0x1800;
        x = fetch_x_ & 31;
        y = window_line_;
      } else {
        map = (lcdc_ & 0x08) ? 0x1C00 : 0x1800;
        x = (fetch_x_ + scx_ / 8) & 31;
        y = (ly_ + scy_) & 0xFF;
      }
      fetch_tile_ = vram_[size_t(map + (y / 8) * 32 + x)];
      fetch_attr_ = cgb_mode_ ? vram_[0x2000 + size_t(map + (y / 8) * 32 + x)] : 0;
      break;
    }
    case 3: fetch_low_ = tile_byte(fetch_tile_, row, false, use_8000, bank); break;
    case 5: fetch_high_ = tile_byte(fetch_tile_, row, true, use_8000, bank); break;
    case 6:
      if (bg_size_ != 0) return;  // wait for the FIFO to empty
      for (int b = 0; b < 8; ++b) {
        const int bit = (fetch_attr_ & 0x20) ? b : 7 - b;  // (CGB: X flip)
        bg_fifo_[b] = {u8(((fetch_high_ >> bit) & 1) << 1 | ((fetch_low_ >> bit) & 1)), u8(fetch_attr_ & 7),
                       u8(fetch_attr_ >> 7), 0};
      }
      bg_head_ = 0;
      bg_size_ = 8;
      fetch_x_++;
      fetch_step_ = 0;
      return;
    default: break;
  }
  fetch_step_++;
}

void Ppu::fetch_sprite_step() {
  if (--sprite_step_ != 0) return;
  Sprite& s = sprites_[sprite_index_];
  s.fetched = 1;
  const int height = (lcdc_ & 0x04) ? 16 : 8;
  int row = ly_ + 16 - s.y;
  if (s.attr & 0x40) row = height - 1 - row;
  u8 tile = s.tile;
  if (height == 16) tile = u8((tile & 0xFE) | (row >= 8 ? 1 : 0));
  row &= 7;
  const size_t bank = cgb_mode_ && (s.attr & 0x08) ? 0x2000 : 0;
  const u8 low = vram_[bank + size_t(tile * 16 + row * 2)], high = vram_[bank + size_t(tile * 16 + row * 2 + 1)];
  const bool oam_order = cgb_hw_ && !(opri_ & 1);
  for (int c = 0; c < 8; ++c) {
    const int bit = (s.attr & 0x20) ? c : 7 - c;
    const u8 color = u8(((high >> bit) & 1) << 1 | ((low >> bit) & 1));
    const int i = int(s.x) - 8 + c - int(lx_);
    if (i < 0 || i >= 8 || color == 0) continue;
    // An earlier sprite wins (DMG: X order, as fetched); on the CGB the lower OAM index.
    if (obj_fifo_[i].color != 0 && !(oam_order && s.index < obj_fifo_[i].index)) continue;
    const u8 palette = cgb_mode_ ? u8(s.attr & 7) : u8((s.attr >> 4) & 1);
    obj_fifo_[i] = {color, palette, u8((s.attr >> 7) & 1), s.index};
  }
}

void Ppu::output_pixel() {
  if (bg_size_ == 0) return;
  // The window starts here: the FIFO is cleared and the fetcher restarts on it.
  if (!fetch_window_ && (lcdc_ & 0x20) && wy_hit_ && wx_ < 167 &&
      (int(lx_) + 7 == wx_ || (wx_ < 7 && lx_ == 0))) {
    fetch_window_ = true;
    window_drawn_ = true;
    fetch_x_ = 0;
    fetch_step_ = 0;
    bg_size_ = 0;
    // (the background's SCX discard does not carry into the window: at WX = 7
    // the HUD of Link's Awakening DX shifted with the fine scroll)
    discard_ = wx_ < 7 ? u8(7 - wx_) : 0;
    return;
  }
  const Pixel bg = bg_fifo_[bg_head_++];
  --bg_size_;
  if (discard_) {
    --discard_;
    return;
  }
  const Pixel obj = obj_fifo_[0];
  for (int i = 0; i < 7; ++i) obj_fifo_[i] = obj_fifo_[i + 1];
  obj_fifo_[7] = {};
  back_[ly_ * kWidth + lx_] = mix(bg, obj);
  if (lx_ + 1 == kWidth) last_mode3_dots_ = u16(dot_ - mode3_start_dot_ + 1);
  if (++lx_ == kWidth) {  // (the last pixel: mode 0; the mode-0 interrupt rose 3 dots ago)
    mode_ = 0;
    drawing_ = false;
    hblank_event_ = true;
  }
}

u16 Ppu::color(const std::array<u8, 64>& ram, int palette, int index) const {
  const size_t at = size_t(palette * 8 + index * 2);
  return u16(0x8000 | ((ram[at + 1] << 8 | ram[at]) & 0x7FFF));
}

u16 Ppu::mix(const Pixel& bg, const Pixel& obj) const {
  if (cgb_mode_) {
    // LCDC bit 0 off: sprites over everything; else BG colours 1-3 win when
    // the tile's attribute or the sprite asks for it.
    const bool obj_wins = obj.color && (lcdc_ & 0x02) &&
                          (!(lcdc_ & 0x01) || bg.color == 0 || (!bg.priority && !obj.priority));
    return obj_wins ? color(obj_pal_, obj.palette, obj.color) : color(bg_pal_, bg.palette, bg.color);
  }
  const u8 bg_color = (lcdc_ & 0x01) ? bg.color : 0;
  u8 shade = (lcdc_ & 0x01) ? u8((bgp_ >> (bg_color * 2)) & 3) : 0;
  bool obj_wins = false;
  if (obj.color && (lcdc_ & 0x02) && !(obj.priority && bg_color)) {
    const u8 pal = obj.palette ? obp1_ : obp0_;
    shade = u8((pal >> (obj.color * 2)) & 3);
    obj_wins = true;
  }
  if (!cgb_hw_) return shade;
  // The CGB's DMG compatibility mode: the shade picks a colour of BG palette 0,
  // or of sprite palette 0/1.
  return obj_wins ? color(obj_pal_, obj.palette, shade) : color(bg_pal_, 0, shade);
}

void Ppu::end_line() {
  if (ly_ < 144 && window_drawn_) ++window_line_;
  first_line_ = false;
  oam_free_ = false;
  ++ly_;
  if (ly_ == 154) {
    ly_ = 0;
    wy_hit_ = false;
    window_line_ = 0;
  }
  ly_reg_ = ly_;
  lyc_flag_ = false;
}



void Ppu::update_stat_line() {
  // While LY changes (the first M-cycle of a line) the comparison reads false.
  lyc_flag_ = ly_reg_ == lyc_ && !(dot_ < 4 && !first_line_);
  // (The mode-0 source rises with the last pixel, before STAT shows mode 0.)
  const bool line = ((stat_ & 0x40) && lyc_flag_) ||
                    // (line 0's first dots show mode 0 after V-blank, but the mode-0
                    // source stays low: SameSuite hdma_mode0)
                    ((stat_ & 0x08) && ((mode_ == 0 && !(ly_ == 0 && dot_ < kMode2Visible && !first_line_)) ||
                                        (drawing_ && lx_ + kPixelLatency >= kWidth))) ||
                    ((stat_ & 0x10) && mode_ == 1) || ((stat_ & 0x20) && mode_ == 2) ||
                    // the mode-2 source rises with the line, before STAT shows it (line 144 too;
                    // on the CGB that one an M-cycle before V-blank: mooneye vblank_stat_intr-C)
                    ((stat_ & 0x20) && dot_ < kMode2Visible && ly_ <= 144 && !first_line_) ||
                    (cgb_hw_ && (stat_ & 0x20) && ly_ == 143 && dot_ >= kLineDots - 4);
  if (line && !stat_line_) irq_ |= IrqStat;
  stat_line_ = line;
}

u8 Ppu::read(u16 addr) const {
  switch (addr) {
    case 0xFF40: return lcdc_;
    case 0xFF41: return u8(0x80 | (stat_ & 0x78) | (lyc_flag_ ? 0x04 : 0) | ((lcdc_ & 0x80) ? mode_ : 0));
    case 0xFF42: return scy_;
    case 0xFF43: return scx_;
    case 0xFF44: return (lcdc_ & 0x80) ? ly_reg_ : 0;
    case 0xFF45: return lyc_;
    case 0xFF47: return bgp_;
    case 0xFF48: return obp0_;
    case 0xFF49: return obp1_;
    case 0xFF4A: return wy_;
    case 0xFF4B: return wx_;
    case 0xFF4F: return cgb_hw_ ? u8(0xFE | vram_bank_) : 0xFF;
    case 0xFF68: return cgb_hw_ ? u8(0x40 | bcps_) : 0xFF;
    case 0xFF69: return !cgb_mode_ ? u8(0xFF) : ((lcdc_ & 0x80) && mode_ == 3) ? u8(0xFF) : bg_pal_[bcps_ & 63];
    case 0xFF6A: return cgb_hw_ ? u8(0x40 | ocps_) : 0xFF;
    case 0xFF6B: return !cgb_mode_ ? u8(0xFF) : ((lcdc_ & 0x80) && mode_ == 3) ? u8(0xFF) : obj_pal_[ocps_ & 63];
    case 0xFF6C: return cgb_mode_ ? u8(0xFE | opri_) : 0xFF;
    default: return 0xFF;
  }
}

u8 Ppu::write(u16 addr, u8 value) {
  u8 requested = 0;
  switch (addr) {
    case 0xFF40: {
      const bool was_on = lcdc_ & 0x80;
      lcdc_ = value;
      if (was_on && !(value & 0x80)) {  // off: the LCD goes blank, LY 0
        ly_ = ly_reg_ = 0;
        dot_ = 0;
        mode_ = 0;
        oam_lock_ = vram_lock_ = drawing_ = false;
        frame_.fill(white());
        // The comparison stops with its result kept (stat_lyc_onoff); the
        // STAT line keeps only that source.
        stat_line_ = (stat_ & 0x40) && lyc_flag_;
      } else if (!was_on && (value & 0x80)) {  // on: line 0 without an OAM scan; the first frame not shown
        ly_ = ly_reg_ = 0;
        dot_ = kLcdOnDot;
        mode_ = 0;
        oam_lock_ = vram_lock_ = drawing_ = false;
        first_line_ = true;
        oam_free_ = true;
        skip_frame_ = true;
        wy_hit_ = false;
        window_line_ = 0;
        // The comparison runs again at once (LY 0 vs LYC): a rise requests
        // the interrupt, reported by the next tick.
        const u8 saved = irq_;
        irq_ = 0;
        update_stat_line();
        requested |= irq_;
        irq_ = saved;
      }
      break;
    }
    case 0xFF41: {
      // The DMG's STAT write bug: for a moment every source is enabled, so a
      // write in H-blank, V-blank or with LY = LYC requests the interrupt.
      // The Color does not have it (SameSuite hdma_mode0).
      if (!cgb_hw_ && (lcdc_ & 0x80) && !stat_line_ && (mode_ == 0 || mode_ == 1 || lyc_flag_)) requested |= IrqStat;
      stat_ = u8(value & 0x78);
      break;
    }
    case 0xFF42: scy_ = value; break;
    case 0xFF43: scx_ = value; break;
    case 0xFF45: lyc_ = value; break;
    case 0xFF47: bgp_ = value; break;
    case 0xFF48: obp0_ = value; break;
    case 0xFF49: obp1_ = value; break;
    case 0xFF4A: wy_ = value; break;
    case 0xFF4B: wx_ = value; break;
    case 0xFF4F:
      if (cgb_mode_) vram_bank_ = value & 1;
      break;
    case 0xFF68:
      if (cgb_hw_) bcps_ = u8(value & 0xBF);
      break;
    case 0xFF6A:
      if (cgb_hw_) ocps_ = u8(value & 0xBF);
      break;
    case 0xFF69: case 0xFF6B: {
      // Palette data: not written while the PPU draws, but the index still
      // moves on when it auto-increments.
      if (!cgb_mode_) break;  // (locked once a DMG game's compatibility mode is set)
      u8& ps = addr == 0xFF69 ? bcps_ : ocps_;
      auto& ram = addr == 0xFF69 ? bg_pal_ : obj_pal_;
      if (!((lcdc_ & 0x80) && mode_ == 3)) ram[ps & 63] = value;
      if (ps & 0x80) ps = u8(0x80 | ((ps + 1) & 63));
      break;
    }
    case 0xFF6C:
      if (cgb_mode_) opri_ = value & 1;
      break;
    default: break;
  }
  return requested;
}

void Ppu::serialize(Archive& ar) {
  ar.io(cgb_hw_);
  ar.io(cgb_mode_);
  ar.io(vram_bank_);
  ar.io(bcps_);
  ar.io(ocps_);
  ar.io(opri_);
  ar.io(bg_pal_);
  ar.io(obj_pal_);
  ar.io(hblank_event_);
  ar.io(fetch_attr_);
  ar.io(vram_);
  ar.io(oam_);
  ar.io(frame_);
  ar.io(back_);
  ar.io(lcdc_);
  ar.io(stat_);
  ar.io(scy_);
  ar.io(scx_);
  ar.io(lyc_);
  ar.io(bgp_);
  ar.io(obp0_);
  ar.io(obp1_);
  ar.io(wy_);
  ar.io(wx_);
  ar.io(ly_);
  ar.io(ly_reg_);
  ar.io(mode_);
  ar.io(lyc_flag_);
  ar.io(stat_line_);
  ar.io(irq_pending_);
  ar.io(oam_free_);
  ar.io(oam_lock_);
  ar.io(vram_lock_);
  ar.io(first_line_);
  ar.io(skip_frame_);
  ar.io(dot_);
  ar.io(frame_count_);
  ar.io(wy_hit_);
  ar.io(window_active_);
  ar.io(window_drawn_);
  ar.io(window_line_);
  ar.io(sprites_);
  ar.io(sprite_count_);
  ar.io(bg_fifo_);
  ar.io(bg_size_);
  ar.io(bg_head_);
  ar.io(obj_fifo_);
  ar.io(lx_);
  ar.io(drawing_);
  ar.io(discard_);
  ar.io(fetch_step_);
  ar.io(fetch_x_);
  ar.io(fetch_tile_);
  ar.io(fetch_low_);
  ar.io(fetch_high_);
  ar.io(fetch_window_);
  ar.io(initial_delay_);
  ar.io(sprite_step_);
  ar.io(sprite_index_);
  ar.io(sprite_wait_);
  ar.io(last_sprite_column_);
  ar.io(latency_stop_);
  // What the drawing indexes arrays with.
  ar.require(ly_ < 154 && dot_ < kLineDots && mode_ < 4 && vram_bank_ < 2);
  ar.require(sprite_count_ <= sprites_.size() && sprite_index_ < sprites_.size());
  ar.require(bg_size_ <= 8 && bg_head_ + bg_size_ <= 8 && fetch_step_ <= 6);
  ar.require(!drawing_ || (lx_ < kWidth && ly_ < kHeight));
  for (const Pixel& p : bg_fifo_) ar.require(p.color < 4 && p.palette < 8);
  for (const Pixel& p : obj_fifo_) ar.require(p.color < 4 && p.palette < 8);
}

}  // namespace emu::gb
