// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "gb/core/apu.h"

#include <cmath>
#include <cstdlib>

namespace emu::gb {

namespace {

// $FF10-$FF2F: the bits that always read 1 (write-only and unused bits).
constexpr u8 kReadMask[0x20] = {
    0x80, 0x3F, 0x00, 0xFF, 0xBF,  // NR10-NR14
    0xFF, 0x3F, 0x00, 0xFF, 0xBF,  // (NR20) NR21-NR24
    0x7F, 0xFF, 0x9F, 0xFF, 0xBF,  // NR30-NR34
    0xFF, 0xFF, 0x00, 0x00, 0xBF,  // (NR40) NR41-NR44
    0x00, 0x00, 0x70,              // NR50 NR51 NR52
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
};

constexpr u8 kDuty[4] = {0b00000001, 0b10000001, 0b10000111, 0b01111110};  // step 0 is bit 7
constexpr u8 kNoiseDivisor[8] = {2, 4, 8, 12, 16, 20, 24, 28};               // M-cycles (8, 16, 32... clocks)
constexpr float kCapacitorCharge = 0.99866f;  // per output sample (0.999958 per clock, ^32)

}  // namespace

// ---- envelope ---------------------------------------------------------------

void Apu::Envelope::trigger(u8 nrx2) {
  initial = u8(nrx2 >> 4);
  add = u8((nrx2 >> 3) & 1);
  period = u8(nrx2 & 7);
  volume = initial;
  timer = period ? period : 8;
  running = true;
}

void Apu::Envelope::clock() {
  if (!period || !running) return;
  if (--timer) return;
  timer = period;
  if (add && volume < 15) ++volume;
  else if (!add && volume > 0) --volume;
  else running = false;
}

void Apu::Envelope::serialize(Archive& ar) {
  ar.io(initial);
  ar.io(add);
  ar.io(period);
  ar.io(volume);
  ar.io(timer);
  ar.io(running);
  ar.require(volume < 16);
}

void Apu::Square::serialize(Archive& ar) {
  ar.io(on);
  ar.io(dac);
  ar.io(length_enable);
  ar.io(duty);
  ar.io(step);
  ar.io(length);
  ar.io(freq);
  ar.io(timer);
  env.serialize(ar);
  ar.require(duty < 4 && step < 8);
}

void Apu::Wave::serialize(Archive& ar) {
  ar.io(on);
  ar.io(dac);
  ar.io(length_enable);
  ar.io(length);
  ar.io(volume_code);
  ar.io(freq);
  ar.io(timer);
  ar.io(position);
  ar.io(buffer);
  ar.io(read_age);
  ar.require(volume_code < 4 && position < 32);
}

void Apu::Noise::serialize(Archive& ar) {
  ar.io(on);
  ar.io(dac);
  ar.io(length_enable);
  ar.io(length);
  ar.io(nr43);
  ar.io(lfsr);
  ar.io(timer);
  env.serialize(ar);
}

// ---- power ------------------------------------------------------------------

void Apu::reset() {
  regs_.fill(0);
  power_ = false;
  fs_step_ = 0;
  sq_[0] = sq_[1] = Square{};
  shadow_ = 0;
  sweep_timer_ = 0;
  sweep_enabled_ = sweep_negated_ = false;
  wave_ = Wave{};
  noise_ = Noise{};
  nr50_ = nr51_ = 0;
  pcm_[0] = pcm_[1] = 0;
  acc_l_ = acc_r_ = 0;
  acc_n_ = 0;
  cap_l_ = cap_r_ = 0;
  samples_.clear();
}

void Apu::post_boot() {
  reset();
  power_ = true;
  // (Pan Docs' table, as in GameBoy::kPostBootIo before the APU existed.)
  const std::pair<int, u8> regs[] = {{0x00, 0x80}, {0x01, 0xBF}, {0x02, 0xF3}, {0x04, 0xBF}, {0x06, 0x3F},
                                     {0x09, 0xBF}, {0x0A, 0x7F}, {0x0C, 0x9F}, {0x0E, 0xBF}, {0x13, 0xBF}};
  for (auto [i, v] : regs) regs_[size_t(i)] = v;
  nr50_ = regs_[0x14] = 0x77;
  nr51_ = regs_[0x15] = 0xF3;
  sq_[0].on = true;  // the boot sound's channel, its envelope run down
  sq_[0].dac = true;
  sq_[0].duty = 2;
  sq_[0].timer = 1;
  sq_[0].env.add = 0;
  sq_[0].env.period = 3;
  sq_[0].env.volume = 0;
  sq_[0].env.running = false;
}

// ---- clocks ------------------------------------------------------------------

void Apu::tick() {
  if (power_) {
    for (Square& s : sq_) {
      if (--s.timer == 0) {
        s.timer = u16(2048 - s.freq);
        s.step = u8((s.step + 1) & 7);
      }
    }
    // The wave channel steps every 2 clocks: twice an M-cycle.
    for (int half = 0; half < 2; ++half) {
      if (wave_.read_age < 255) ++wave_.read_age;
      if (wave_.on && --wave_.timer == 0) {
        wave_.timer = u16(2048 - wave_.freq);
        wave_.position = u8((wave_.position + 1) & 31);
        wave_.buffer = regs_[0x20 + wave_.position / 2];
        wave_.read_age = 0;
      }
    }
    if (noise_.on && --noise_.timer == 0) {
      const int shift = noise_.nr43 >> 4;
      noise_.timer = u32(kNoiseDivisor[noise_.nr43 & 7]) << shift;
      if (shift < 14) {
        const u16 x = u16((noise_.lfsr ^ (noise_.lfsr >> 1)) & 1);
        noise_.lfsr = u16((noise_.lfsr >> 1) | (x << 14));
        if (noise_.nr43 & 0x08) noise_.lfsr = u16((noise_.lfsr & ~0x40) | (x << 6));
      }
    }
  }
  mix();
}

void Apu::frame_sequencer_step() {
  if (!power_) return;
  switch (fs_step_) {
    case 0: case 4: clock_lengths(); break;
    case 2: case 6: clock_lengths(); clock_sweep(); break;
    case 7:
      sq_[0].env.clock();
      sq_[1].env.clock();
      noise_.env.clock();
      break;
    default: break;
  }
  fs_step_ = u8((fs_step_ + 1) & 7);
}

void Apu::clock_lengths() {
  auto clock = [](bool enable, u16& length, bool& on) {
    if (enable && length && --length == 0) on = false;
  };
  clock(sq_[0].length_enable, sq_[0].length, sq_[0].on);
  clock(sq_[1].length_enable, sq_[1].length, sq_[1].on);
  clock(wave_.length_enable, wave_.length, wave_.on);
  clock(noise_.length_enable, noise_.length, noise_.on);
}

u16 Apu::sweep_calc() {
  const u8 nr10 = regs_[0x00];
  const u16 delta = u16(shadow_ >> (nr10 & 7));
  u16 next;
  if (nr10 & 0x08) {
    next = u16(shadow_ - delta);
    sweep_negated_ = true;
  } else {
    next = u16(shadow_ + delta);
  }
  if (next > 2047) sq_[0].on = false;
  return next;
}

void Apu::clock_sweep() {
  if (--sweep_timer_ != 0) return;
  const u8 nr10 = regs_[0x00];
  const u8 period = u8((nr10 >> 4) & 7);
  sweep_timer_ = period ? period : 8;
  if (!sweep_enabled_ || !period) return;
  const u16 next = sweep_calc();
  if (next <= 2047 && (nr10 & 7)) {
    shadow_ = next;
    sq_[0].freq = next;
    sweep_calc();  // (checked again, not used)
  }
}

// ---- output -----------------------------------------------------------------

void Apu::mix() {
  s32 left = 0, right = 0, raw_left = 0, raw_right = 0;
  if (power_) {
    // peak: the channel's current full level (its volume), for the clean output.
    auto add = [&](int ch, bool dac, int digital, bool playing, int peak) {
      if (!dac) return;
      // The DAC: 0-15 -> -15..15. Clean: centred on the channel's own level,
      // silent when not playing.
      const int analog = playing ? 2 * digital - peak : 0, raw = 2 * digital - 15;
      if (nr51_ & (0x10 << ch)) left += analog, raw_left += raw;
      if (nr51_ & (0x01 << ch)) right += analog, raw_right += raw;
    };
    int digital[4];
    for (int c = 0; c < 2; ++c) {
      const Square& s = sq_[c];
      const int d = s.on && ((kDuty[s.duty] >> (7 - s.step)) & 1) ? s.env.volume : 0;
      digital[c] = d;
      add(c, s.dac, d, s.on, s.env.volume);
    }
    {
      int d = 0;
      if (wave_.on && wave_.volume_code) {
        const int sample = (wave_.position & 1) ? (wave_.buffer & 0x0F) : (wave_.buffer >> 4);
        d = sample >> (wave_.volume_code - 1);
      }
      digital[2] = d;
      add(2, wave_.dac, d, wave_.on && wave_.volume_code, wave_.volume_code ? 15 >> (wave_.volume_code - 1) : 0);
    }
    digital[3] = noise_.on && !(noise_.lfsr & 1) ? noise_.env.volume : 0;
    add(3, noise_.dac, digital[3], noise_.on, noise_.env.volume);
    pcm_[0] = u8(digital[0] | digital[1] << 4);
    pcm_[1] = u8(digital[2] | digital[3] << 4);
    left *= ((nr50_ >> 4) & 7) + 1;
    right *= (nr50_ & 7) + 1;
    raw_left *= ((nr50_ >> 4) & 7) + 1;
    raw_right *= (nr50_ & 7) + 1;
  }
  acc_l_ += left;
  acc_r_ += right;
  raw_l_ += raw_left;
  raw_r_ += raw_right;
  if (++acc_n_ < 8) return;
  // 8 M-cycles a sample; the console's output capacitor takes the DC away.
  auto filter = [](s32 acc, float& cap) {
    const float in = float(acc) / 8.0f * 48.0f;  // (4 channels at full volume: +-23040)
    const float out = in - cap;
    cap = in - out * kCapacitorCharge;
    return out;
  };
  float out_l = filter(acc_l_, cap_l_), out_r = filter(acc_r_, cap_r_);
  if (!clean_) out_l = filter(raw_l_, raw_cap_l_), out_r = filter(raw_r_, raw_cap_r_);
  auto clamp = [](float v) { return s16(v > 32767.f ? 32767 : v < -32768.f ? -32768 : int(v)); };
  samples_.push_back(clamp(out_l));
  samples_.push_back(clamp(out_r));
  acc_l_ = acc_r_ = 0;
  raw_l_ = raw_r_ = 0;
  acc_n_ = 0;
}

// ---- registers ----------------------------------------------------------------

u8 Apu::read(u16 addr) const {
  if (addr == 0xFF76 || addr == 0xFF77) return pcm_[addr - 0xFF76];  // PCM12, PCM34 (CGB)
  const size_t i = addr - 0xFF10;
  if (addr >= 0xFF30) {
    // While the wave channel plays, the DMG gives the CPU wave RAM only in the
    // moment the channel reads it (then the byte it read); otherwise $FF.
    // (The CGB gives the byte the channel is on, any time.)
    if (wave_.on) return (cgb_ || wave_.read_age == 0) ? regs_[0x20 + wave_.position / 2] : 0xFF;
    return regs_[i];
  }
  if (addr == 0xFF26)
    return u8(0x70 | (power_ ? 0x80 : 0) | (sq_[0].on ? 1 : 0) | (sq_[1].on ? 2 : 0) | (wave_.on ? 4 : 0) |
              (noise_.on ? 8 : 0));
  if (i >= 0x17) return 0xFF;  // ($FF27-$FF2F: unused)
  return u8(regs_[i] | kReadMask[i]);
}

void Apu::write_nrx4_length(bool& length_enable, u16& length, bool& on, u8 value, u16 max) {
  const bool was = length_enable;
  length_enable = value & 0x40;
  // Enabled in the first half of a length period (the next step will not
  // clock lengths): clocked once at once.
  if (!was && length_enable && !length_next_clocks() && length) {
    if (--length == 0 && !(value & 0x80)) on = false;
  }
  if (value & 0x80) {
    if (length == 0) length = (length_enable && !length_next_clocks()) ? u16(max - 1) : max;
  }
}

void Apu::trigger_square(int ch) {
  Square& s = sq_[ch];
  // The first duty step comes 2 M-cycles late from silence, 1 when the channel
  // was already playing (SameSuite channel_1/2_delay, _restart).
  s.timer = u16(2048 - s.freq + (s.on ? 1 : 2));
  s.on = s.dac;
  s.env.trigger(regs_[size_t(ch * 5 + 2)]);
  if (ch == 0) {
    const u8 nr10 = regs_[0x00];
    shadow_ = s.freq;
    const u8 period = u8((nr10 >> 4) & 7);
    sweep_timer_ = period ? period : 8;
    sweep_enabled_ = period || (nr10 & 7);
    sweep_negated_ = false;
    if (nr10 & 7) sweep_calc();
  }
}

void Apu::trigger_wave() {
  // The DMG: re-triggered just as the channel reads, the first 4 bytes of wave
  // RAM take the byte (or the aligned 4 bytes) it was about to read.
  if (!cgb_ && wave_.on && wave_.timer == 1) {
    const int next = ((wave_.position + 1) & 31) / 2;
    if (next < 4) regs_[0x20] = regs_[size_t(0x20 + next)];
    else
      for (int k = 0; k < 4; ++k) regs_[size_t(0x20 + k)] = regs_[size_t(0x20 + (next & ~3) + k)];
  }
  wave_.on = wave_.dac;
  wave_.position = 0;
  wave_.timer = u16(2048 - wave_.freq + 3);  // (the first read comes 6 clocks late)
}

void Apu::trigger_noise() {
  const u32 late = noise_.on ? 2 : 1;  // M-cycles, playing already or not (SameSuite channel_4_lfsr*)
  noise_.on = noise_.dac;
  noise_.lfsr = 0x7FFF;
  noise_.timer = u32(kNoiseDivisor[noise_.nr43 & 7]) << (noise_.nr43 >> 4);
  noise_.timer += late;
  noise_.env.trigger(regs_[0x11]);  // (NR42)
}

void Apu::write(u16 addr, u8 value) {
  const size_t i = addr - 0xFF10;
  if (addr >= 0xFF30) {
    if (wave_.on) {
      if (cgb_ || wave_.read_age == 0) regs_[0x20 + wave_.position / 2] = value;
      return;
    }
    regs_[i] = value;
    return;
  }
  if (addr == 0xFF26) {
    const bool on = value & 0x80;
    if (power_ && !on) {  // off: every register cleared (the DMG keeps the length counters)
      const u16 lengths[4] = {sq_[0].length, sq_[1].length, wave_.length, noise_.length};
      for (size_t r = 0; r < 0x16; ++r) regs_[r] = 0;
      sq_[0] = sq_[1] = Square{};
      wave_ = Wave{};
      noise_ = Noise{};
      if (!cgb_) {  // (the CGB clears them too)
        sq_[0].length = lengths[0];
        sq_[1].length = lengths[1];
        wave_.length = lengths[2];
        noise_.length = lengths[3];
      }
      shadow_ = 0;
      sweep_timer_ = 0;
      sweep_enabled_ = sweep_negated_ = false;
      nr50_ = nr51_ = 0;
    } else if (!power_ && on) {
      fs_step_ = 0;  // (the next step is 0)
      sq_[0].step = sq_[1].step = 0;
      wave_.buffer = 0;
    }
    power_ = on;
    return;
  }
  if (i >= 0x17) return;
  if (!power_) {
    if (cgb_) return;
    // Powered off, the DMG still lets the length counters be loaded.
    switch (addr) {
      case 0xFF11: sq_[0].length = u16(64 - (value & 63)); break;
      case 0xFF16: sq_[1].length = u16(64 - (value & 63)); break;
      case 0xFF1B: wave_.length = u16(256 - value); break;
      case 0xFF20: noise_.length = u16(64 - (value & 63)); break;
      default: break;
    }
    return;
  }
  const u8 old = regs_[i];
  regs_[i] = value;
  switch (addr) {
    case 0xFF10:
      if (sweep_negated_ && (old & 0x08) && !(value & 0x08)) sq_[0].on = false;  // negate cleared after use
      break;
    case 0xFF11: case 0xFF16: {
      Square& s = sq_[addr == 0xFF11 ? 0 : 1];
      s.duty = u8(value >> 6);
      s.length = u16(64 - (value & 63));
      break;
    }
    case 0xFF12: case 0xFF17: case 0xFF21: {
      Envelope& env = addr == 0xFF12 ? sq_[0].env : addr == 0xFF17 ? sq_[1].env : noise_.env;  // (NR12, NR22, NR42)
      bool& dac = addr == 0xFF12 ? sq_[0].dac : addr == 0xFF17 ? sq_[1].dac : noise_.dac;
      bool& on = addr == 0xFF12 ? sq_[0].on : addr == 0xFF17 ? sq_[1].on : noise_.on;
      if (on) {  // "zombie mode": writing the envelope while it plays nudges the volume
        u8 v = env.volume;
        if (!(old & 7) && env.running) v = u8((v + 1) & 15);
        else if (!(old & 8)) v = u8((v + 2) & 15);
        if ((old ^ value) & 8) v = u8((16 - v) & 15);
        env.volume = v;
      }
      env.add = u8((value >> 3) & 1);
      env.period = u8(value & 7);
      dac = (value & 0xF8) != 0;
      if (!dac) on = false;
      break;
    }
    case 0xFF13: sq_[0].freq = u16((sq_[0].freq & 0x700) | value); break;
    case 0xFF18: sq_[1].freq = u16((sq_[1].freq & 0x700) | value); break;
    case 0xFF14: case 0xFF19: {
      const int ch = addr == 0xFF14 ? 0 : 1;
      Square& s = sq_[ch];
      s.freq = u16((s.freq & 0xFF) | (value & 7) << 8);
      write_nrx4_length(s.length_enable, s.length, s.on, value, 64);
      if (value & 0x80) trigger_square(ch);
      break;
    }
    case 0xFF1A:
      wave_.dac = value & 0x80;
      if (!wave_.dac) wave_.on = false;
      break;
    case 0xFF1B: wave_.length = u16(256 - value); break;
    case 0xFF1C: wave_.volume_code = u8((value >> 5) & 3); break;
    case 0xFF1D: wave_.freq = u16((wave_.freq & 0x700) | value); break;
    case 0xFF1E:
      wave_.freq = u16((wave_.freq & 0xFF) | (value & 7) << 8);
      write_nrx4_length(wave_.length_enable, wave_.length, wave_.on, value, 256);
      if (value & 0x80) trigger_wave();
      break;
    case 0xFF20: noise_.length = u16(64 - (value & 63)); break;
    case 0xFF22: noise_.nr43 = value; break;
    case 0xFF23:
      write_nrx4_length(noise_.length_enable, noise_.length, noise_.on, value, 64);
      if (value & 0x80) trigger_noise();
      break;
    case 0xFF24: nr50_ = value; break;
    case 0xFF25: nr51_ = value; break;
    default: break;
  }
}

void Apu::serialize(Archive& ar) {
  ar.io(regs_);
  ar.io(power_);
  ar.io(fs_step_);
  sq_[0].serialize(ar);
  sq_[1].serialize(ar);
  ar.io(shadow_);
  ar.io(sweep_timer_);
  ar.io(sweep_enabled_);
  ar.io(sweep_negated_);
  wave_.serialize(ar);
  noise_.serialize(ar);
  ar.io(nr50_);
  ar.io(nr51_);
  ar.io(cgb_);
  ar.io(pcm_);
  ar.io(acc_l_);
  ar.io(acc_r_);
  ar.io(acc_n_);
  ar.io(cap_l_);
  ar.io(cap_r_);
  if (ar.loading()) raw_l_ = raw_r_ = 0;
  ar.require(fs_step_ < 8 && acc_n_ < 8 && std::abs(s64(acc_l_)) < 100000 && std::abs(s64(acc_r_)) < 100000);
  ar.require(std::isfinite(cap_l_) && std::isfinite(cap_r_) && std::abs(cap_l_) < 1e6f && std::abs(cap_r_) < 1e6f);
}

}  // namespace emu::gb
