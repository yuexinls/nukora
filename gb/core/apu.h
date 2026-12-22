// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <array>
#include <vector>

#include "common/archive.h"
#include "common/types.h"

namespace emu::gb {

// The DMG's sound: two square channels (the first with a frequency sweep), a
// 32-sample wave channel and a noise channel, mixed to two outputs.
//
// The channels run on the CPU clock, M-cycle by M-cycle (the wave channel in
// 2-clock steps, the precision its RAM access rules need). The frame
// sequencer that clocks length counters (256 Hz), sweep (128 Hz) and
// envelopes (64 Hz) steps on the falling edge of DIV's bit 4, so writing DIV
// moves it, as on hardware. The quirks blargg's dmg_sound checks are here:
// lengths clocked an extra time when enabled in the first half of a length
// period, sweep overflow checks and the negate lock-out, register masks and
// power-off (everything cleared but the length counters, which the DMG still
// lets the CPU load), wave RAM reachable while the channel plays only in the
// moment the channel reads it, and the DMG's wave RAM corruption when the
// channel is re-triggered just as it reads.
//
// Output: each M-cycle's mix, averaged over 8 M-cycles: stereo s16 at
// 131072 Hz, through a high-pass filter like the console's output capacitor.
class Apu {
 public:
  static constexpr int kSampleRate = 4194304 / 32;

  void set_cgb(bool on) { cgb_ = on; }  // the CGB's differences (before reset)
  // The output: as the hardware's DACs (each channel's DC moves with its
  // volume and on/off, so notes start with a thump the output capacitor then
  // takes away), or "clean": each playing channel centred on zero, so
  // volume changes, envelopes and DACs switching make no clicks. A setting,
  // not state (the registers and PCM12/34 are the same either way).
  void set_clean_output(bool on) { clean_ = on; }
  void reset();                  // power-on: everything off
  void post_boot();
  void silence_boot_sound() { sq_[0].on = false; }  // (the Super Game Boy plays none)              // the DMG boot ROM's hand-over (its "ding" over: channel 1 on, silent)
  void tick();                   // one M-cycle
  void frame_sequencer_step();   // DIV bit 4 fell (the console calls this)

  u8 read(u16 addr) const;       // $FF10-$FF3F
  void write(u16 addr, u8 value);

  std::vector<s16>& samples() { return samples_; }  // interleaved stereo, taken by the console

  void serialize(Archive& ar);

 private:
  struct Envelope {
    u8 initial = 0, add = 0, period = 0;  // NRx2
    u8 volume = 0, timer = 0;
    bool running = false;
    void trigger(u8 nrx2);
    void clock();
    void serialize(Archive& ar);
  };
  struct Square {
    bool on = false, dac = false, length_enable = false;
    u8 duty = 0, step = 0;
    u16 length = 0;  // counts down to 0
    u16 freq = 0;
    u16 timer = 0;   // M-cycles to the next duty step
    Envelope env;
    void serialize(Archive& ar);
  };
  struct Wave {
    bool on = false, dac = false, length_enable = false;
    u16 length = 0;
    u8 volume_code = 0;
    u16 freq = 0;
    u16 timer = 0;   // 2-clock units to the next sample
    u8 position = 0; // 0-31
    u8 buffer = 0;   // the last sample read
    u8 read_age = 255;  // clocks since the channel last read wave RAM (for the CPU's access)
    void serialize(Archive& ar);
  };
  struct Noise {
    bool on = false, dac = false, length_enable = false;
    u16 length = 0;
    u8 nr43 = 0;
    u16 lfsr = 0x7FFF;
    u32 timer = 0;   // M-cycles to the next LFSR step
    Envelope env;
    void serialize(Archive& ar);
  };

  bool length_next_clocks() const { return (fs_step_ & 1) == 0; }  // the next frame-sequencer step clocks lengths
  void write_nrx4_length(bool& length_enable, u16& length, bool& on, u8 value, u16 max);
  u16 sweep_calc();
  void trigger_square(int ch);
  void trigger_wave();
  void trigger_noise();
  void clock_lengths();
  void clock_sweep();
  void mix();

  std::array<u8, 0x30> regs_{};  // $FF10-$FF3F as written (wave RAM at $20-$2F)
  bool power_ = false;
  u8 fs_step_ = 0;  // the frame-sequencer step to run next (0-7)
  Square sq_[2];
  // Sweep (channel 1)
  u16 shadow_ = 0;
  u8 sweep_timer_ = 0;
  bool sweep_enabled_ = false, sweep_negated_ = false;
  Wave wave_;
  Noise noise_;
  u8 nr50_ = 0, nr51_ = 0;
  bool cgb_ = false;
  bool clean_ = true;   // (not saved: a setting)
  u8 pcm_[2] = {};  // PCM12, PCM34: the channels' digital outputs (CGB)
  // Output
  s32 acc_l_ = 0, acc_r_ = 0;
  u8 acc_n_ = 0;
  float cap_l_ = 0, cap_r_ = 0;  // the high-pass filter's capacitors
  // The same for the output as the hardware's, mixed only when that is chosen.
  // The ones above always follow the clean output and are the ones saved, so
  // the setting never changes a state (recordings compare states). Not saved.
  s32 raw_l_ = 0, raw_r_ = 0;
  float raw_cap_l_ = 0, raw_cap_r_ = 0;
  std::vector<s16> samples_;
};

}  // namespace emu::gb
