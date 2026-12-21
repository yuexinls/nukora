// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "frontend/cheats.h"

#include <cctype>
#include <cstring>

namespace emu::frontend {

namespace {

int genie_digit(char c) {
  static const char* letters = "APZLGITYEOXUKSVN";
  c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  for (int i = 0; i < 16; ++i)
    if (letters[i] == c) return i;
  return -1;
}

bool hex(const std::string& s, u32 max, u32& out) {
  if (s.empty() || s.size() > 8) return false;
  out = 0;
  for (char c : s) {
    const int d = std::isdigit(static_cast<unsigned char>(c)) ? c - '0'
                  : (c >= 'a' && c <= 'f')                    ? c - 'a' + 10
                  : (c >= 'A' && c <= 'F')                    ? c - 'A' + 10
                                                              : -1;
    if (d < 0) return false;
    out = out * 16 + static_cast<u32>(d);
  }
  return out <= max;
}

}  // namespace

// SNES Game Genie: "XXXX-XXXX", hex digits standing for others
// (DF4709156BC8A23E -> 0-F); the first two make the value, the other six an
// address whose bit groups are shuffled (Mesen2's decoder and bsnes' agree).
bool decode_snes_game_genie(const std::string& code, Cheat& out) {
  if (code.size() != 9 || code[4] != '-') return false;
  static const char kDigits[] = "DF4709156BC8A23E";
  u32 raw = 0;
  for (size_t i = 0; i < code.size(); ++i) {
    if (i == 4) continue;
    const char c = static_cast<char>(std::toupper(static_cast<unsigned char>(code[i])));
    const char* at = std::strchr(kDigits, c);
    if (!c || !at) return false;
    raw = raw << 4 | static_cast<u32>(at - kDigits);
  }
  out.kind = Cheat::Kind::ReadPatch;
  out.value = static_cast<u8>(raw >> 24);
  out.address = ((raw & 0x3C00) << 10) | ((raw & 0x3C) << 14) | ((raw & 0xF00000) >> 8) | ((raw & 0x03) << 10) |
                ((raw & 0xC000) >> 6) | ((raw & 0xF0000) >> 12) | ((raw & 0x3C0) >> 6);
  out.compare = -1;
  return true;
}

// Game Boy Game Genie "ABC-DEF-GHI": AB the new value, FCDE the address with F
// inverted, G and I the byte expected there (scrambled); H is a check digit
// nobody relies on (Pan Docs, "Game Genie/Shark Cheats").
bool decode_gb_game_genie(const std::string& code, Cheat& out) {
  std::string d;
  for (size_t i = 0; i < code.size(); ++i) {
    if (code[i] == '-') {
      if (i != 3 && i != 7) return false;
      continue;
    }
    d += code[i];
  }
  const bool dashed = d.size() != code.size();
  if ((d.size() != 6 && d.size() != 9) || (dashed && code.size() != d.size() + d.size() / 3 - 1)) return false;
  u32 n[9] = {};
  for (size_t i = 0; i < d.size(); ++i)
    if (!hex(d.substr(i, 1), 0xF, n[i])) return false;
  out.kind = Cheat::Kind::ReadPatch;
  out.value = static_cast<u8>(n[0] << 4 | n[1]);
  out.address = (n[5] ^ 0xF) << 12 | n[2] << 8 | n[3] << 4 | n[4];
  out.compare = -1;
  if (out.address >= 0x8000) return false;  // (the device sits on the cartridge's ROM)
  if (d.size() == 9) {
    const u32 gi = n[6] << 4 | n[8];
    out.compare = static_cast<int>(((gi >> 2 | gi << 6) & 0xFF) ^ 0xBA);
  }
  return true;
}

bool decode_gameshark(const std::string& code, Cheat& out) {
  u32 v = 0;
  if (code.size() != 8 || !hex(code, 0xFFFFFFFFu, v)) return false;
  const u32 type = v >> 24, address = (v & 0xFF) << 8 | ((v >> 8) & 0xFF);
  out.kind = Cheat::Kind::RamWrite;
  out.value = static_cast<u8>(v >> 16);
  out.compare = -1;
  out.address = address;
  if (type <= 0x01) return (address >= 0xA000 && address < 0xE000) || (address >= 0xFF80 && address < 0xFFFF);
  // A bank by number: only in its own window; elsewhere the type changes nothing.
  if (type >= 0x80 && type <= 0x8F) {
    if (address >= 0xA000 && address < 0xC000) out.address |= type << 16;
    return address >= 0xA000 && address < 0xE000;
  }
  if (type >= 0x90 && type <= 0x97) {
    if (address >= 0xD000 && address < 0xE000 && type != 0x90) out.address |= type << 16;
    return address >= 0xA000 && address < 0xE000;
  }
  return false;
}

bool decode_game_genie(const std::string& code, Cheat& out) {
  if (code.size() != 6 && code.size() != 8) return false;
  int n[8] = {};
  for (size_t i = 0; i < code.size(); ++i)
    if ((n[i] = genie_digit(code[i])) < 0) return false;
  // The letters' bits are shuffled into address, value and compare (nesdev wiki).
  out.kind = Cheat::Kind::ReadPatch;
  out.address = 0x8000u + static_cast<u32>(((n[3] & 7) << 12) | ((n[5] & 7) << 8) | ((n[4] & 8) << 8) |
                                           ((n[2] & 7) << 4) | ((n[1] & 8) << 4) | (n[4] & 7) | (n[3] & 8));
  if (code.size() == 6) {
    out.value = static_cast<u8>(((n[1] & 7) << 4) | ((n[0] & 8) << 4) | (n[0] & 7) | (n[5] & 8));
    out.compare = -1;
  } else {
    out.value = static_cast<u8>(((n[1] & 7) << 4) | ((n[0] & 8) << 4) | (n[0] & 7) | (n[7] & 8));
    out.compare = ((n[7] & 7) << 4) | ((n[6] & 8) << 4) | (n[6] & 7) | (n[5] & 8);
  }
  return true;
}

bool parse_cheat(const std::string& system_id, const std::string& text, const std::vector<MemoryRegion>& ram,
                 std::vector<Cheat>& out, std::string& error) {
  out.clear();
  std::vector<std::string> parts;
  std::string cur;
  for (char c : text + ' ') {
    if (c == '+' || c == ',' || c == ';' || std::isspace(static_cast<unsigned char>(c))) {
      if (!cur.empty()) parts.push_back(cur);
      cur.clear();
    } else {
      cur += c;
    }
  }
  if (parts.empty()) {
    error = "Type a code";
    return false;
  }
  for (const std::string& p : parts) {
    Cheat c;
    const size_t colon = p.find(':');
    if (colon == std::string::npos) {
      if (system_id == "nes" && decode_game_genie(p, c)) {
        out.push_back(c);
        continue;
      }
      if (system_id == "snes" && decode_snes_game_genie(p, c)) {
        out.push_back(c);
        continue;
      }
      const bool game_boy = system_id == "gb" || system_id == "gbc";
      if (game_boy && (decode_gb_game_genie(p, c) || decode_gameshark(p, c))) {
        out.push_back(c);
        continue;
      }
      u32 par = 0;
      if (system_id == "snes" && p.size() == 8 && hex(p, 0xFFFFFFFFu, par)) {  // Pro Action Replay: AAAAAAVV
        c.address = par >> 8;
        c.value = static_cast<u8>(par);
        c.kind = Cheat::Kind::ReadPatch;
        for (const MemoryRegion& r : ram)
          if (r.mapped && c.address >= r.address && c.address < r.address + r.size) c.kind = Cheat::Kind::RamWrite;
        out.push_back(c);
        continue;
      }
      error = "'" + p + "' is not a code Nukora knows" +
              (system_id == "nes"    ? " (Game Genie: 6 or 8 letters)"
               : system_id == "snes" ? " (Game Genie: XXXX-XXXX; Pro Action Replay: 8 hex digits)"
               : game_boy            ? " (Game Genie: XXX-XXX or XXX-XXX-XXX; GameShark: 8 hex digits)"
                                     : "");
      return false;
    }
    std::string addr = p.substr(0, colon);
    const std::string val = p.substr(colon + 1);
    const size_t q = addr.find('?');
    u32 a = 0, v = 0, cmp = 0;
    const bool has_compare = q != std::string::npos;
    if (!hex(addr.substr(0, q), 0xFFFFFFu, a) || !hex(val, 0xFF, v) || (has_compare && !hex(addr.substr(q + 1), 0xFF, cmp))) {
      error = "'" + p + "': write it as address:value in hex, like 0075:09";
      return false;
    }
    c.address = a;
    c.value = static_cast<u8>(v);
    c.kind = Cheat::Kind::ReadPatch;
    if (has_compare) {
      c.compare = static_cast<int>(cmp);
    } else {
      for (const MemoryRegion& r : ram)
        if (r.mapped && a >= r.address && a < r.address + r.size) c.kind = Cheat::Kind::RamWrite;
      // (the Game Boys: everything from $8000 is RAM, even a bank not in place right now)
      if ((system_id == "gb" || system_id == "gbc") && a >= 0x8000) c.kind = Cheat::Kind::RamWrite;
    }
    out.push_back(c);
  }
  return true;
}

}  // namespace emu::frontend
