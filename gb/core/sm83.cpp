// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "gb/core/sm83.h"

namespace emu::gb {

void Sm83::reset() {
  r_ = Registers{};
  ime_ = false;
  ei_delay_ = 0;
  halted_ = halt_bug_ = stopped_ = locked_ = false;
}

void Sm83::step() {
  if (locked_ || stopped_) {
    idle(r_.pc);
    return;
  }
  if (ei_delay_ && --ei_delay_ == 0) ime_ = true;
  if (halted_) {
    if (!bus_.pending_interrupts()) {
      idle(r_.pc);
      return;
    }
    halted_ = false;  // any requested and enabled interrupt wakes the CPU, IME or not
  }
  if (ime_ && bus_.pending_interrupts()) {
    dispatch_interrupt();
    return;
  }
  u8 op;
  if (halt_bug_) {  // HALT with IME off and an interrupt already pending: PC fails to advance once
    halt_bug_ = false;
    op = read(r_.pc);
  } else {
    op = fetch();
  }
  execute(op);
}

// Five M-cycles. The vector is chosen after the high byte of PC is pushed and
// before the low byte: if that push overwrote IE ($FFFF) and no enabled
// interrupt is left, the CPU jumps to $0000 and no IF bit is cleared
// (mooneye's ie_push).
void Sm83::dispatch_interrupt() {
  ime_ = false;
  ei_delay_ = 0;
  idle(r_.pc);
  idle(r_.pc);
  write(--r_.sp, u8(r_.pc >> 8));
  const u8 pending = bus_.pending_interrupts();
  u16 vector = 0;
  for (int bit = 0; bit < 5; ++bit) {
    if (pending & (1 << bit)) {
      vector = u16(0x40 + bit * 8);
      bus_.acknowledge_interrupt(bit);
      break;
    }
  }
  write(--r_.sp, u8(r_.pc));
  r_.pc = vector;
  idle(r_.pc);
}

bool Sm83::condition(int cc) const {
  switch (cc & 3) {
    case 0: return !(r_.f & FlagZ);
    case 1: return (r_.f & FlagZ) != 0;
    case 2: return !(r_.f & FlagC);
    default: return (r_.f & FlagC) != 0;
  }
}

u8 Sm83::reg8(int index) {
  switch (index & 7) {
    case 0: return r_.b;
    case 1: return r_.c;
    case 2: return r_.d;
    case 3: return r_.e;
    case 4: return r_.h;
    case 5: return r_.l;
    case 6: return read(r_.hl());
    default: return r_.a;
  }
}

void Sm83::set_reg8(int index, u8 v) {
  switch (index & 7) {
    case 0: r_.b = v; break;
    case 1: r_.c = v; break;
    case 2: r_.d = v; break;
    case 3: r_.e = v; break;
    case 4: r_.h = v; break;
    case 5: r_.l = v; break;
    case 6: write(r_.hl(), v); break;
    default: r_.a = v; break;
  }
}

void Sm83::alu(int op, u8 v) {
  op &= 7;
  const u8 a = r_.a;
  switch (op) {
    case 0:    // ADD
    case 1: {  // ADC
      const int carry = (op == 1 && (r_.f & FlagC)) ? 1 : 0;
      const int sum = a + v + carry;
      r_.a = u8(sum);
      r_.f = u8((r_.a == 0 ? FlagZ : 0) | (((a & 0xF) + (v & 0xF) + carry) > 0xF ? FlagH : 0) | (sum > 0xFF ? FlagC : 0));
      break;
    }
    case 2:    // SUB
    case 3:    // SBC
    case 7: {  // CP
      const int carry = (op == 3 && (r_.f & FlagC)) ? 1 : 0;
      const int diff = a - v - carry;
      const u8 result = u8(diff);
      r_.f = u8((result == 0 ? FlagZ : 0) | FlagN | (((a & 0xF) - (v & 0xF) - carry) < 0 ? FlagH : 0) |
                (diff < 0 ? FlagC : 0));
      if (op != 7) r_.a = result;
      break;
    }
    case 4:  // AND
      r_.a = u8(a & v);
      r_.f = u8((r_.a == 0 ? FlagZ : 0) | FlagH);
      break;
    case 5:  // XOR
      r_.a = u8(a ^ v);
      r_.f = r_.a == 0 ? FlagZ : 0;
      break;
    default:  // OR
      r_.a = u8(a | v);
      r_.f = r_.a == 0 ? FlagZ : 0;
      break;
  }
}

u8 Sm83::inc8(u8 v) {
  const u8 result = u8(v + 1);
  r_.f = u8((r_.f & FlagC) | (result == 0 ? FlagZ : 0) | ((v & 0xF) == 0xF ? FlagH : 0));
  return result;
}

u8 Sm83::dec8(u8 v) {
  const u8 result = u8(v - 1);
  r_.f = u8((r_.f & FlagC) | (result == 0 ? FlagZ : 0) | FlagN | ((v & 0xF) == 0 ? FlagH : 0));
  return result;
}

u8 Sm83::rotate(int op, u8 v) {
  u8 result;
  bool carry;
  switch (op & 7) {
    case 0: carry = v & 0x80; result = u8(v << 1 | v >> 7); break;                     // RLC
    case 1: carry = v & 0x01; result = u8(v >> 1 | v << 7); break;                     // RRC
    case 2: carry = v & 0x80; result = u8(v << 1 | ((r_.f & FlagC) ? 1 : 0)); break;   // RL
    case 3: carry = v & 0x01; result = u8(v >> 1 | ((r_.f & FlagC) ? 0x80 : 0)); break;  // RR
    case 4: carry = v & 0x80; result = u8(v << 1); break;                               // SLA
    case 5: carry = v & 0x01; result = u8((v >> 1) | (v & 0x80)); break;                // SRA
    case 6: carry = false; result = u8(v << 4 | v >> 4); break;                         // SWAP
    default: carry = v & 0x01; result = u8(v >> 1); break;                              // SRL
  }
  r_.f = u8((result == 0 ? FlagZ : 0) | (carry ? FlagC : 0));
  return result;
}

u16 Sm83::add_sp_e(u8 e) {
  const u16 sp = r_.sp;
  r_.f = u8((((sp & 0xF) + (e & 0xF)) > 0xF ? FlagH : 0) | (((sp & 0xFF) + e) > 0xFF ? FlagC : 0));
  return u16(sp + s8(e));
}

void Sm83::execute(u8 op) {
  // The regular blocks first: LD r,r' ($40-$7F) and the ALU ($80-$BF).
  if (op >= 0x40 && op < 0x80) {
    if (op == 0x76) {  // HALT
      if (!ime_ && bus_.pending_interrupts()) halt_bug_ = true;  // (not halted: falls through, PC stuck once)
      else halted_ = true;
      return;
    }
    set_reg8(op >> 3, reg8(op));
    return;
  }
  if (op >= 0x80 && op < 0xC0) {
    alu(op >> 3, reg8(op));
    return;
  }

  switch (op) {
    case 0x00: return;  // NOP

    // LD rr,nn
    case 0x01: r_.set_bc(fetch16()); return;
    case 0x11: r_.set_de(fetch16()); return;
    case 0x21: r_.set_hl(fetch16()); return;
    case 0x31: r_.sp = fetch16(); return;

    // LD (rr),A and LD A,(rr); HL+ and HL-
    case 0x02: write(r_.bc(), r_.a); return;
    case 0x12: write(r_.de(), r_.a); return;
    case 0x22: write(r_.hl(), r_.a); r_.set_hl(u16(r_.hl() + 1)); return;
    case 0x32: write(r_.hl(), r_.a); r_.set_hl(u16(r_.hl() - 1)); return;
    case 0x0A: r_.a = read(r_.bc()); return;
    case 0x1A: r_.a = read(r_.de()); return;
    case 0x2A: r_.a = read(r_.hl()); r_.set_hl(u16(r_.hl() + 1)); return;
    case 0x3A: r_.a = read(r_.hl()); r_.set_hl(u16(r_.hl() - 1)); return;

    // INC rr / DEC rr: one internal cycle with rr on the address bus
    case 0x03: idle(r_.bc()); r_.set_bc(u16(r_.bc() + 1)); return;
    case 0x13: idle(r_.de()); r_.set_de(u16(r_.de() + 1)); return;
    case 0x23: idle(r_.hl()); r_.set_hl(u16(r_.hl() + 1)); return;
    case 0x33: idle(r_.sp); r_.sp = u16(r_.sp + 1); return;
    case 0x0B: idle(r_.bc()); r_.set_bc(u16(r_.bc() - 1)); return;
    case 0x1B: idle(r_.de()); r_.set_de(u16(r_.de() - 1)); return;
    case 0x2B: idle(r_.hl()); r_.set_hl(u16(r_.hl() - 1)); return;
    case 0x3B: idle(r_.sp); r_.sp = u16(r_.sp - 1); return;

    // INC r / DEC r / LD r,n
    case 0x04: case 0x0C: case 0x14: case 0x1C: case 0x24: case 0x2C: case 0x3C:
      set_reg8(op >> 3, inc8(reg8(op >> 3)));
      return;
    case 0x05: case 0x0D: case 0x15: case 0x1D: case 0x25: case 0x2D: case 0x3D:
      set_reg8(op >> 3, dec8(reg8(op >> 3)));
      return;
    case 0x34: { const u16 hl = r_.hl(); write(hl, inc8(read(hl))); return; }
    case 0x35: { const u16 hl = r_.hl(); write(hl, dec8(read(hl))); return; }
    case 0x06: case 0x0E: case 0x16: case 0x1E: case 0x26: case 0x2E: case 0x36: case 0x3E:
      set_reg8(op >> 3, fetch());
      return;

    // Rotates on A: Z always cleared
    case 0x07: r_.a = rotate(0, r_.a); r_.f &= FlagC; return;  // RLCA
    case 0x0F: r_.a = rotate(1, r_.a); r_.f &= FlagC; return;  // RRCA
    case 0x17: r_.a = rotate(2, r_.a); r_.f &= FlagC; return;  // RLA
    case 0x1F: r_.a = rotate(3, r_.a); r_.f &= FlagC; return;  // RRA

    case 0x08: {  // LD (nn),SP
      const u16 addr = fetch16();
      write(addr, u8(r_.sp));
      write(u16(addr + 1), u8(r_.sp >> 8));
      return;
    }

    // ADD HL,rr: Z kept
    case 0x09: case 0x19: case 0x29: case 0x39: {
      const u16 hl = r_.hl();
      const u16 v = op == 0x09 ? r_.bc() : op == 0x19 ? r_.de() : op == 0x29 ? hl : r_.sp;
      idle(r_.pc);
      const int sum = hl + v;
      r_.f = u8((r_.f & FlagZ) | (((hl & 0xFFF) + (v & 0xFFF)) > 0xFFF ? FlagH : 0) | (sum > 0xFFFF ? FlagC : 0));
      r_.set_hl(u16(sum));
      return;
    }

    case 0x10:  // STOP: a two-byte opcode (the second byte is skipped)
      r_.pc++;
      stopped_ = true;
      bus_.stop();
      return;

    // JR e, JR cc,e
    case 0x18: case 0x20: case 0x28: case 0x30: case 0x38: {
      const s8 e = s8(fetch());
      if (op == 0x18 || condition((op >> 3) - 4)) {
        idle(r_.pc);
        r_.pc = u16(r_.pc + e);
      }
      return;
    }

    case 0x27: {  // DAA
      u8 a = r_.a;
      bool carry = r_.f & FlagC;
      if (!(r_.f & FlagN)) {
        if (carry || a > 0x99) a = u8(a + 0x60), carry = true;
        if ((r_.f & FlagH) || (a & 0x0F) > 0x09) a = u8(a + 0x06);
      } else {
        if (carry) a = u8(a - 0x60);
        if (r_.f & FlagH) a = u8(a - 0x06);
      }
      r_.a = a;
      r_.f = u8((a == 0 ? FlagZ : 0) | (r_.f & FlagN) | (carry ? FlagC : 0));
      return;
    }
    case 0x2F: r_.a = u8(~r_.a); r_.f |= FlagN | FlagH; return;              // CPL
    case 0x37: r_.f = u8((r_.f & FlagZ) | FlagC); return;                     // SCF
    case 0x3F: r_.f = u8((r_.f & FlagZ) | ((r_.f & FlagC) ^ FlagC)); return;  // CCF

    // RET cc, RET, RETI
    case 0xC0: case 0xC8: case 0xD0: case 0xD8:
      idle(r_.pc);
      if (condition((op >> 3) & 3)) {
        r_.pc = pop16();
        idle(r_.pc);
      }
      return;
    case 0xC9: r_.pc = pop16(); idle(r_.pc); return;
    case 0xD9: r_.pc = pop16(); idle(r_.pc); ime_ = true; ei_delay_ = 0; return;  // RETI: no delay

    // POP / PUSH
    case 0xC1: r_.set_bc(pop16()); return;
    case 0xD1: r_.set_de(pop16()); return;
    case 0xE1: r_.set_hl(pop16()); return;
    case 0xF1: r_.set_af(pop16()); return;
    case 0xC5: idle(r_.sp); push16(r_.bc()); return;
    case 0xD5: idle(r_.sp); push16(r_.de()); return;
    case 0xE5: idle(r_.sp); push16(r_.hl()); return;
    case 0xF5: idle(r_.sp); push16(r_.af()); return;

    // JP nn, JP cc,nn, JP HL
    case 0xC3: case 0xC2: case 0xCA: case 0xD2: case 0xDA: {
      const u16 target = fetch16();
      if (op == 0xC3 || condition((op >> 3) & 3)) {
        idle(target);
        r_.pc = target;
      }
      return;
    }
    case 0xE9: r_.pc = r_.hl(); return;

    // CALL nn, CALL cc,nn
    case 0xCD: case 0xC4: case 0xCC: case 0xD4: case 0xDC: {
      const u16 target = fetch16();
      if (op == 0xCD || condition((op >> 3) & 3)) {
        idle(r_.sp);
        push16(r_.pc);
        r_.pc = target;
      }
      return;
    }

    // ALU A,n
    case 0xC6: case 0xCE: case 0xD6: case 0xDE: case 0xE6: case 0xEE: case 0xF6: case 0xFE:
      alu(op >> 3, fetch());
      return;

    // RST
    case 0xC7: case 0xCF: case 0xD7: case 0xDF: case 0xE7: case 0xEF: case 0xF7: case 0xFF:
      idle(r_.sp);
      push16(r_.pc);
      r_.pc = u16(op & 0x38);
      return;

    case 0xCB: execute_cb(); return;

    // The $FF00 page and absolute A loads
    case 0xE0: write(u16(0xFF00 | fetch()), r_.a); return;
    case 0xF0: r_.a = read(u16(0xFF00 | fetch())); return;
    case 0xE2: write(u16(0xFF00 | r_.c), r_.a); return;
    case 0xF2: r_.a = read(u16(0xFF00 | r_.c)); return;
    case 0xEA: write(fetch16(), r_.a); return;
    case 0xFA: r_.a = read(fetch16()); return;

    // SP arithmetic
    case 0xE8: {  // ADD SP,e
      const u8 e = fetch();
      idle(r_.pc);
      r_.sp = add_sp_e(e);
      idle(r_.pc);
      return;
    }
    case 0xF8: {  // LD HL,SP+e
      const u8 e = fetch();
      r_.set_hl(add_sp_e(e));
      idle(r_.pc);
      return;
    }
    case 0xF9: idle(r_.hl()); r_.sp = r_.hl(); return;  // LD SP,HL

    case 0xF3: ime_ = false; ei_delay_ = 0; return;  // DI
    case 0xFB:                                      // EI: IME on after the next instruction
      if (!ime_ && !ei_delay_) ei_delay_ = 2;  // (EI; EI: the first one's delay still ends after the second)
      return;

    default:  // D3 DB DD E3 E4 EB EC ED F4 FC FD
      locked_ = true;
      return;
  }
}

void Sm83::execute_cb() {
  const u8 op = fetch();
  const int index = op & 7;
  const int bit = (op >> 3) & 7;
  switch (op >> 6) {
    case 0: set_reg8(index, rotate(op >> 3, reg8(index))); return;
    case 1: {  // BIT: C kept
      const u8 v = reg8(index);
      r_.f = u8((r_.f & FlagC) | FlagH | ((v & (1 << bit)) ? 0 : FlagZ));
      return;
    }
    case 2: set_reg8(index, u8(reg8(index) & ~(1 << bit))); return;  // RES
    default: set_reg8(index, u8(reg8(index) | (1 << bit))); return;  // SET
  }
}

void Sm83::serialize(Archive& ar) {
  ar.io(r_.a);
  ar.io(r_.f);
  ar.io(r_.b);
  ar.io(r_.c);
  ar.io(r_.d);
  ar.io(r_.e);
  ar.io(r_.h);
  ar.io(r_.l);
  ar.io(r_.sp);
  ar.io(r_.pc);
  ar.io(ime_);
  ar.io(ei_delay_);
  ar.io(halted_);
  ar.io(halt_bug_);
  ar.io(stopped_);
  ar.io(locked_);
}

}  // namespace emu::gb
