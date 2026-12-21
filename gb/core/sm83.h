// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include "common/archive.h"
#include "common/types.h"

namespace emu::gb {

// Sharp SM83: the CPU of the Game Boy and Game Boy Color.
//
// Cycle accuracy: every M-cycle (4 clocks; 2 in CGB double speed) is one call
// to the Bus: read(), write() or idle(). The rest of the console (PPU, timer,
// APU, DMA) catches up inside those calls, so a register read in the middle
// of an instruction sees the hardware as it is at that cycle. Verified
// against SingleStepTests' sm83 suite: every register, the memory, every
// cycle's kind, address and value.
//
// Instructions are modelled as "fetch the opcode, then execute": the real
// chip fetches the next opcode during the last cycle of the current one, but
// the cycle counts and the bus activity come out the same, and interrupts are
// sampled at the same point (between two instructions).
class Sm83 {
 public:
  class Bus {
   public:
    virtual ~Bus() = default;
    virtual u8 read(u16 addr) = 0;
    virtual void write(u16 addr, u8 value) = 0;
    // A cycle with no memory access. `addr` is what the CPU puts on the
    // address bus meanwhile (INC/DEC rr put rr there: the DMG's OAM bug).
    virtual void idle(u16 addr) = 0;
    // IE & IF & $1F: the interrupts that are requested and enabled.
    virtual u8 pending_interrupts() = 0;
    // Clears bit `bit` of IF (the interrupt being dispatched).
    virtual void acknowledge_interrupt(int bit) = 0;
    // STOP was executed (DMG: low-power mode until a button; CGB: the speed
    // switch when KEY1 asks for it). Called after the opcode's cycles.
    virtual void stop() {}
  };

  enum Flag : u8 { FlagC = 0x10, FlagH = 0x20, FlagN = 0x40, FlagZ = 0x80 };

  struct Registers {
    u8 a = 0, f = 0, b = 0, c = 0, d = 0, e = 0, h = 0, l = 0;
    u16 sp = 0, pc = 0;
    u16 bc() const { return u16(b << 8 | c); }
    u16 de() const { return u16(d << 8 | e); }
    u16 hl() const { return u16(h << 8 | l); }
    u16 af() const { return u16(a << 8 | f); }
    void set_bc(u16 v) { b = u8(v >> 8), c = u8(v); }
    void set_de(u16 v) { d = u8(v >> 8), e = u8(v); }
    void set_hl(u16 v) { h = u8(v >> 8), l = u8(v); }
    void set_af(u16 v) { a = u8(v >> 8), f = u8(v & 0xF0); }
  };

  explicit Sm83(Bus& bus) : bus_(bus) {}

  // Clears the state (registers to zero, IME off, not halted). The console
  // sets the registers afterwards: the boot ROM's start, or its end state.
  void reset();
  // One instruction, one interrupt dispatch, or one M-cycle of HALT/STOP or
  // of a locked CPU.
  void step();

  Registers& regs() { return r_; }
  const Registers& regs() const { return r_; }
  bool ime() const { return ime_; }
  void set_ime(bool on) { ime_ = on, ei_delay_ = 0; }
  bool halted() const { return halted_; }
  bool stopped() const { return stopped_; }
  void leave_stop() { stopped_ = false; }  // (the console: a button, or the speed switch done)
  // An undefined opcode (D3, DB, DD, E3, E4, EB, EC, ED, F4, FC, FD) hangs the
  // chip until power-off: no interrupt can wake it.
  bool locked() const { return locked_; }

  void serialize(Archive& ar);

 private:
  u8 read(u16 addr) { return bus_.read(addr); }
  void write(u16 addr, u8 v) { bus_.write(addr, v); }
  void idle(u16 addr) { bus_.idle(addr); }
  u8 fetch() { return read(r_.pc++); }
  u16 fetch16() {
    const u8 lo = fetch();
    return u16(lo | fetch() << 8);
  }
  void push16(u16 v) {
    write(--r_.sp, u8(v >> 8));
    write(--r_.sp, u8(v));
  }
  u16 pop16() {
    const u8 lo = read(r_.sp++);
    return u16(lo | read(r_.sp++) << 8);
  }

  bool condition(int cc) const;  // 0 NZ, 1 Z, 2 NC, 3 C
  u8 reg8(int index);             // B C D E H L (HL) A; (HL) reads memory
  void set_reg8(int index, u8 v); // (HL) writes memory
  void alu(int op, u8 v);         // ADD ADC SUB SBC AND XOR OR CP
  u8 inc8(u8 v);
  u8 dec8(u8 v);
  u8 rotate(int op, u8 v);        // CB 00-3F: RLC RRC RL RR SLA SRA SWAP SRL
  u16 add_sp_e(u8 e);             // SP + signed e, with ADD SP,e's flags

  void dispatch_interrupt();
  void execute(u8 op);
  void execute_cb();

  Bus& bus_;
  Registers r_;
  bool ime_ = false;
  u8 ei_delay_ = 0;   // EI: 2, counted down before each step; IME on at 0
  bool halted_ = false;
  bool halt_bug_ = false;  // the next opcode fetch does not advance PC
  bool stopped_ = false;
  bool locked_ = false;
};

}  // namespace emu::gb
