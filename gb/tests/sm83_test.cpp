// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// The SM83 against SingleStepTests' sm83 suite
// (https://github.com/SingleStepTests/sm83, MIT): 1000 tests per opcode
// (00-FF and CB 00-FF), each one instruction from a known state. Checked: the
// registers, IME, the memory, and every M-cycle: read, write or internal,
// with the address and value of reads and writes. (The suite gives internal
// cycles whatever address was last on the bus; ours carry the address the
// chip really drives, so only their place is compared.)
//
// HALT (76) and STOP (10) are checked for registers only: the suite models
// them as three-cycle instructions, which neither is on hardware (HALT waits
// for an interrupt; STOP skips a byte). Their real behaviour is checked by the
// mooneye and blargg ROMs.
//
//   sm83_test <folder with the v1/*.json files> [names like "e8" "cb 46"] [--verbose]
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "common/tests/sst_json.h"
#include "common/tests/test_util.h"
#include "gb/core/sm83.h"

using emu::u16;
using emu::u8;
using emu::gb::Sm83;
using sst::Json;

namespace {

struct State {
  long long pc = 0, sp = 0, a = 0, b = 0, c = 0, d = 0, e = 0, f = 0, h = 0, l = 0, ime = 0, ie = 0;
  std::vector<std::pair<u16, u8>> ram;
};
struct BusCycle {
  long long addr = -1, value = -1;
  std::string kind;  // "r-m", "-wm", "---"
};
struct Test {
  std::string name;
  State initial, final;
  std::vector<BusCycle> cycles;
};

State parse_state(Json& j) {
  State s;
  j.expect('{');
  do {
    const std::string key = j.string();
    j.expect(':');
    if (key == "ram") {
      j.expect('[');
      if (!j.accept(']')) {
        do {
          j.expect('[');
          const long long addr = j.number();
          j.expect(',');
          const long long value = j.number();
          j.expect(']');
          s.ram.emplace_back(u16(addr), u8(value));
        } while (j.accept(','));
        j.expect(']');
      }
      continue;
    }
    const long long v = j.number();
    if (key == "pc") s.pc = v;
    else if (key == "sp") s.sp = v;
    else if (key == "a") s.a = v;
    else if (key == "b") s.b = v;
    else if (key == "c") s.c = v;
    else if (key == "d") s.d = v;
    else if (key == "e") s.e = v;
    else if (key == "f") s.f = v;
    else if (key == "h") s.h = v;
    else if (key == "l") s.l = v;
    else if (key == "ime") s.ime = v;
    else if (key == "ie") s.ie = v;
  } while (j.accept(','));
  j.expect('}');
  return s;
}

void parse_test(Json& j, Test& t) {
  t = Test{};
  j.expect('{');
  do {
    const std::string key = j.string();
    j.expect(':');
    if (key == "name") {
      t.name = j.string();
    } else if (key == "initial") {
      t.initial = parse_state(j);
    } else if (key == "final") {
      t.final = parse_state(j);
    } else if (key == "cycles") {
      j.expect('[');
      if (!j.accept(']')) {
        do {
          BusCycle c;
          j.expect('[');
          c.addr = j.number();
          j.expect(',');
          c.value = j.number();
          j.expect(',');
          c.kind = j.string();
          j.expect(']');
          t.cycles.push_back(std::move(c));
        } while (j.accept(','));
        j.expect(']');
      }
    } else {
      j.skip_value();
    }
  } while (j.accept(','));
  j.expect('}');
}

struct Recorded {
  enum Kind : u8 { Read, Write, Internal } kind;
  u16 addr;
  u8 value;
};

// A flat 64 KiB, with no interrupts (the suite's states have IF = 0).
class TestBus final : public Sm83::Bus {
 public:
  TestBus() : mem(0x10000, 0) {}
  u8 read(u16 addr) override {
    log.push_back({Recorded::Read, addr, mem[addr]});
    return mem[addr];
  }
  void write(u16 addr, u8 value) override {
    mem[addr] = value;
    log.push_back({Recorded::Write, addr, value});
  }
  void idle(u16 addr) override { log.push_back({Recorded::Internal, addr, 0}); }
  u8 pending_interrupts() override { return 0; }
  void acknowledge_interrupt(int) override {}
  std::vector<u8> mem;
  std::vector<Recorded> log;
};

std::string run(const Test& t, bool registers_only) {
  TestBus bus;
  for (auto [addr, v] : t.initial.ram) bus.mem[addr] = v;
  Sm83 cpu(bus);
  cpu.reset();
  auto& r = cpu.regs();
  r.pc = u16(t.initial.pc);
  r.sp = u16(t.initial.sp);
  r.a = u8(t.initial.a);
  r.b = u8(t.initial.b);
  r.c = u8(t.initial.c);
  r.d = u8(t.initial.d);
  r.e = u8(t.initial.e);
  r.f = u8(t.initial.f);
  r.h = u8(t.initial.h);
  r.l = u8(t.initial.l);
  cpu.set_ime(t.initial.ime != 0);
  cpu.step();

  char buf[160];
  std::string out;
  auto differ = [&](const char* what, long long ours, long long theirs) {
    if (ours == theirs) return;
    std::snprintf(buf, sizeof buf, "  %s: %llX, expected %llX\n", what, ours, theirs);
    out += buf;
  };
  if (!registers_only) differ("pc", r.pc, t.final.pc);
  differ("sp", r.sp, t.final.sp);
  differ("a", r.a, t.final.a);
  differ("b", r.b, t.final.b);
  differ("c", r.c, t.final.c);
  differ("d", r.d, t.final.d);
  differ("e", r.e, t.final.e);
  differ("f", r.f, t.final.f);
  differ("h", r.h, t.final.h);
  differ("l", r.l, t.final.l);
  differ("ime", cpu.ime(), t.final.ime);
  for (auto [addr, v] : t.final.ram) {
    if (bus.mem[addr] != v) {
      std::snprintf(buf, sizeof buf, "  ram[%04X]: %02X, expected %02X\n", addr, bus.mem[addr], v);
      out += buf;
    }
  }
  if (registers_only) return out;
  bool ok = bus.log.size() == t.cycles.size();
  for (size_t i = 0; ok && i < t.cycles.size(); ++i) {
    const BusCycle& c = t.cycles[i];
    const Recorded& o = bus.log[i];
    if (c.kind == "---") {
      ok = o.kind == Recorded::Internal;
    } else {
      ok = o.kind == (c.kind[1] == 'w' ? Recorded::Write : Recorded::Read) && o.addr == u16(c.addr) &&
           (c.value < 0 || o.value == u8(c.value));
    }
  }
  if (!ok) {
    out += "  cycles (ours | expected):\n";
    for (size_t i = 0; i < std::max(bus.log.size(), t.cycles.size()); ++i) {
      std::string left = "-", right = "-";
      if (i < bus.log.size()) {
        const Recorded& o = bus.log[i];
        if (o.kind == Recorded::Internal) left = "internal";
        else {
          std::snprintf(buf, sizeof buf, "%s %04X %02X", o.kind == Recorded::Read ? "read " : "write", o.addr, o.value);
          left = buf;
        }
      }
      if (i < t.cycles.size()) {
        const BusCycle& c = t.cycles[i];
        if (c.kind == "---") right = "internal";
        else {
          std::snprintf(buf, sizeof buf, "%s %04llX %3lld", c.kind[1] == 'w' ? "write" : "read ", c.addr, c.value);
          right = buf;
        }
      }
      std::snprintf(buf, sizeof buf, "    %-18s | %s\n", left.c_str(), right.c_str());
      out += buf;
    }
  }
  return out;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: %s <SingleStepTests sm83 v1 folder> [names like e8 \"cb 46\"] [--verbose]\n", argv[0]);
    return 2;
  }
  const std::filesystem::path dir = argv[1];
  bool verbose = false;
  std::vector<std::string> names;
  for (int i = 2; i < argc; ++i) {
    if (std::strcmp(argv[i], "--verbose") == 0) verbose = true;
    else names.push_back(argv[i]);
  }
  if (names.empty()) {
    static const int kUndefined[] = {0xD3, 0xDB, 0xDD, 0xE3, 0xE4, 0xEB, 0xEC, 0xED, 0xF4, 0xFC, 0xFD};
    for (int op = 0; op < 256; ++op) {
      if (op == 0xCB || std::find(std::begin(kUndefined), std::end(kUndefined), op) != std::end(kUndefined)) continue;
      char name[8];
      std::snprintf(name, sizeof name, "%02x", op);
      names.push_back(name);
    }
    for (int op = 0; op < 256; ++op) {
      char name[8];
      std::snprintf(name, sizeof name, "cb %02x", op);
      names.push_back(name);
    }
  }
  long long total = 0, passed = 0;
  int files_failed = 0, files_missing = 0;
  const auto start = std::chrono::steady_clock::now();
  for (const std::string& name : names) {
    std::ifstream in(dir / (name + ".json"), std::ios::binary);
    if (!in) {
      ++files_missing;
      std::fprintf(stderr, "%s: missing\n", name.c_str());
      continue;
    }
    const bool registers_only = name == "76" || name == "10";
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    Json j(text);
    j.expect('[');
    int n = 0, ok = 0, shown = 0;
    Test t;
    if (!j.accept(']')) {
      do {
        parse_test(j, t);
        ++n;
        const std::string diff = run(t, registers_only);
        if (diff.empty()) {
          ++ok;
        } else if (shown < (verbose ? 3 : 1)) {
          ++shown;
          std::fprintf(stderr, "%s: test \"%s\" failed:\n%s", name.c_str(), t.name.c_str(), diff.c_str());
        }
      } while (j.accept(','));
      j.expect(']');
    }
    total += n;
    passed += ok;
    if (ok != n) {
      ++files_failed;
      std::fprintf(stderr, "%s: %d/%d passed\n", name.c_str(), ok, n);
    }
  }
  const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  std::printf("sm83: %lld/%lld tests passed (%zu files, %d with failures, %d missing) in %.1f s\n", passed, total,
              names.size(), files_failed, files_missing, secs);
  if (files_missing == static_cast<int>(names.size())) return 2;
  CHECK(passed == total);
  CHECK(files_missing == 0);
  return test_exit_code("sm83_test");
}
