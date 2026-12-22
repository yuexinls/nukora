// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.
#include "gb/core/icd2.h"

namespace emu::gb {

void Icd2::power() {
  *this = Icd2{};
  buttons_.fill(0xFF);
}

// The same pulses as gb/core/sgb.cpp reads: both lines low, then 128 bits with
// both lines high before each, then a 0.
void Icd2::write_p1(u8 value) {
  value &= 0x30;
  const u8 before = lines_, mask = (control_ >> 4) & 3;
  lines_ = value;
  if ((value & 0x20) && !(before & 0x20)) player_ = u8((player_ + 1) & mask);
  if (value == before) return;
  if (value == 0x00) {
    receiving_ = true;
    ready_ = false;
    bits_ = 0;
  } else if (value == 0x30) {
    ready_ = true;
  } else if (receiving_ && ready_) {
    ready_ = false;
    const bool one = value == 0x10;
    if (bits_ == 128) {
      receiving_ = false;
      if (!one) {
        packet_ = incoming_;
        arrived_ = true;
        ++packets_;
      }
      return;
    }
    u8& b = incoming_[bits_ >> 3];
    b = u8(b >> 1 | (one ? 0x80 : 0));
    ++bits_;
  }
}

u8 Icd2::read_p1(u8 lines) const {
  if ((lines & 0x30) == 0x30) return u8(0x0F - player_);
  const u8 held = buttons_[player_];  // (0 = pressed; Start Select B A, Down Up Left Right)
  u8 out = 0x0F;
  if (!(lines & 0x10)) out &= held;
  if (!(lines & 0x20)) out &= u8(held >> 4);
  return out;
}

void Icd2::lcd_line(int y, const u16* shades) {
  if (y == 0) row_ = 0;
  u8* line = &tiles_[size_t(write_buffer_) * 512 + size_t(y & 7) * 2];
  for (int x = 0; x < 160; x += 8) {
    u8 low = 0, high = 0;
    for (int i = 0; i < 8; ++i) low = u8(low << 1 | (shades[x + i] & 1)), high = u8(high << 1 | (shades[x + i] >> 1 & 1));
    line[x * 2] = low;
    line[x * 2 + 1] = high;
  }
  row_ = u8(y + 1);
  if ((row_ & 7) == 0) write_buffer_ = (write_buffer_ + 1) & 3;
}

u8 Icd2::read(u16 addr, u8 open_bus) {
  if (addr >= 0x7000 && addr < 0x7010) {
    if (addr == 0x7000) arrived_ = false;
    return packet_[addr & 15];
  }
  switch (addr) {
    case 0x6000: return u8((row_ & 0xF8) | write_buffer_);
    case 0x6002: return arrived_ ? 1 : 0;
    case 0x600F: return 0x21;
    case 0x7800: {
      const u8 v = tiles_[size_t(read_buffer_) * 512 + read_at_];
      read_at_ = (read_at_ + 1) & 511;
      return v;
    }
    default: return open_bus;
  }
}

bool Icd2::write(u16 addr, u8 data) {
  switch (addr) {
    case 0x6001:
      read_buffer_ = data & 3;
      read_at_ = 0;
      break;
    case 0x6003: {
      const bool changes = (control_ ^ data) & 0x80;
      control_ = data;
      player_ &= (data >> 4) & 3;
      if (!(data & 0x80)) {  // (held in reset: the Game Boy's lines are high again)
        lines_ = 0x30;
        receiving_ = ready_ = false;
        player_ = row_ = write_buffer_ = 0;
      }
      return changes;
    }
    case 0x6004: case 0x6005: case 0x6006: case 0x6007: buttons_[addr & 3] = data; break;
    default: break;
  }
  return false;
}

void Icd2::serialize(Archive& ar) {
  ar.io(control_);
  ar.io(buttons_);
  ar.io(incoming_);
  ar.io(packet_);
  ar.io(bits_);
  ar.io(lines_);
  ar.io(receiving_);
  ar.io(ready_);
  ar.io(arrived_);
  ar.io(player_);
  ar.io(tiles_);
  ar.io(write_buffer_);
  ar.io(read_buffer_);
  ar.io(row_);
  ar.io(read_at_);
  ar.io(packets_);
  ar.require(bits_ <= 128 && player_ < 4 && write_buffer_ < 4 && read_buffer_ < 4 && read_at_ < 512);
}

}  // namespace emu::gb
