# Nukora: working notes (paste this at the start of every session)

Series goal: C++20 emulators for Nintendo consoles, oldest first. Accuracy-first.
Currently: **NES**. Constraints of the AI-assisted workflow: no network in the
sandbox (except package registries), files don't persist between sessions, no
real window can be opened there. CMake is NOT preinstalled but
`pip install --break-system-packages cmake` works; apt works too (M11:
`apt-get install qt6-base-dev qt6-declarative-dev libsdl2-dev libgl-dev libqt6sql6-sqlite` plus
the qml6-module-qtquick-{controls,templates,layouts,window,dialogs},
qml6-module-qtqml-workerscript and qml6-module-qt-labs-platform packages).
Everything is built and tested headless there (GCC); anything visible or
audible, and MSVC, must be confirmed on the user's machine.

## Status
| Milestone (original plan numbering) | State |
|---|---|
| 1. Scaffolding, ROM loader, core interface | done |
| 2. CPU: all 256 opcodes incl. unofficial; nestest | done: 8991/8991 trace lines identical |
| 3. blargg instr_test-v5, instr_timing, cpu_interrupts_v2 | done: 23/23 (user confirmed on Windows/MSVC) |
| 4+5. PPU: background, scrolling, sprites, sprite-0 hit, VBL/NMI race timing, open bus | done: blargg suite v2 30/30 + pixel tests |
| 6. Controllers + frontend | done. User-verified on Windows with real games (Super Mario Bros., Ice Climber): video, keyboard, gamepad, F5/F8 + slots, F11, F12 (.bmp), pacing all fine. SDL glue + CMake frontend option now confirmed working |
| 7. Mappers + battery saves | done in the sandbox (GCC + CMake 4.x), **not yet run on Windows/MSVC**: mappers 0, 1, 2, 3, 4, 7, 9, 10, 11, 28, 34, 66, 69, 78, 118, 180; blargg mmc3_test 7/7; Holy Mapperel 40/40; `.sav` files |
| 8. APU audio (pulse/triangle/noise/DMC, mixer, resampler) | done in the sandbox, **SDL audio output not yet heard on Windows** |
| 9. Accuracy pass (the user's remaining blargg/nes-test-roms suites) | done in the sandbox: 45 more ROM tests, all passing; **not yet run on Windows** |
| 10. Multi-console foundation (re-planned with the user after M9) | done in the sandbox: Console interface v2, core registry, NES ported, test console, role-based input, save-state file header, IPS/BPS, emulation thread (opt-in); **not yet run on Windows** |
| 11. Qt 6 Quick shell, playable | done in the sandbox (Qt 6.4, offscreen + software renderer): App split into Session + SDL loop, window-free SDL audio/gamepads, `nukora-qt` (menus, scene-graph picture, drag and drop, toasts); **not yet run on Windows with Qt 6.12** |
| 11 (follow-up) | user-verified on Windows (Qt 6.12, 180 Hz screen): smooth with display sync |
| 12. Library manager | done in the sandbox: central data folder (%APPDATA%\Nukora) with import of old saves, game library (SQLite via Qt SQL, games by SHA-1 without dump header, background scan), list page with snapshots, play time, last played, search, sort, favorites, hidden games, settings remembered; **not yet run on Windows** |
| 13. Polish | done: PNG screenshots, settings window (remapping, volume, video), box art + names from libretro, cheats (Game Genie, RAM codes) + mods (IPS/BPS per game), RetroAchievements softcore (rcheevos v12.5.0). User-verified on Windows, with the follow-ups (icon, unlock card, screenshots page, library badges, credits, build speed, display sync, achievement lists kept) |
| Release v0.4.0-alpha | everything to the end of M13 and its follow-ups: docs/release-notes/v0.4.0-alpha.md |
| Release v0.5.0-alpha (prepared) | the SNES and its chips (M14-M27), the rename, the speedrun groundwork, the distribution build (version in common/version.h, install/CPack zip, portable mode, release workflow): docs/release-notes/v0.5.0-alpha.md |
| Release v0.5.1-alpha (released): screenshots as shown | done in the sandbox (Linux Qt 6.4 build, qt_shell_test, app_test, image_scale_test): F12 saves the picture at its on-screen size (Settings > Video, on by default; off = the console's size); **not yet run on Windows** |
| Release v0.5.2-alpha (prepared): RetroAchievements User-Agent names the console played; badge/box-art downloads carry the real version | achievements_test; **not yet run on Windows** |
| SNES core | planned with the user (M14-M20+): see "SNES plan" below |
| 14. 65C816 CPU (snes/core/w65816.*) | done; user-verified on Windows (SingleStepTests in ctest) |
| 15. 5A22 system (snes/core/cpu, ppu, cartridge, snes) | done; user-verified on Windows (all tests pass) |
| 16. SPC700 + S-SMP (snes/core/spc700, apu) | done; user moved on to M17 (and blargg's spc_smp / spc_timer / spc_mem_access_times pass on it) |
| 17. S-DSP (snes/core/dsp) | done: blargg spc_dsp6 (incl. every V1-V9 / misc timing test), snes_dsp_test, .spc player (snes_spc_play); the user listened to the WAVs ("besides popping, good": the pops were analysed, see M17) |
| After M17 (the user's Zelda report) | network requests on their own thread (achievement freezes), NES "no sprite limit" option (off by default), snes_spc_play fade-out |
| After M18 (the user's A Link to the Past report) | Windows ctest 240/256 → the 16 failures were snes_frame_check reading CRCs into a 32-bit `long` (fixed); battery saves written on their own thread; nukora.log (rcheevos at INFO, each achievement's state at load, slow emulation steps, interface stalls); unsupported achievements marked in the list; SNES Game Genie |
| After M19 (the user: "one or two freezes walking around Kakariko") | interface-thread stalls removed: the library's play-time write every 30 s no longer resets the game list (rows update in place), SQLite in WAL mode with synchronous=NORMAL, the library snapshot PNG saved on a pool thread |
| Game Boy core | planned with the user (M28-M34): see "Game Boy plan" below |
| 28. SM83 CPU (gb/core/sm83.*) | done; user-verified on Windows (ctest). Here: SingleStepTests sm83 500,000/500,000 (registers, memory, every M-cycle); blargg cpu_instrs (all 11, 53.5 emulated s) and instr_timing; 32 of mooneye's 75 acceptance tests already (all the CPU timing ones and the timer), see "Game Boy: the SM83 (M28)". Not playable yet (no picture) |
| 29. GB system without picture or sound | done; user-verified on Windows (ctest). Here: MBC1 (+ MBC1M multicarts), MBC2, MBC3 (+ RTC, MBC30), MBC5 (+ rumble), OAM DMA, joypad, STOP, optional DMG boot ROM, the DMG's post-boot I/O; mooneye 82/82 of the tests that need no PPU (all acceptance but ppu/ and other models' boot tests, and all of emulator-only's MBC tests), blargg mem_timing and mem_timing-2, gb_system_test. See "Game Boy: the system (M29)" |
| 30. DMG PPU + first playable Game Boy | done; the user played Pokémon Red and Link's Awakening on Windows ("work like a charm"). Here: pixel-FIFO PPU (gb/core/ppu.*), GbConsole (gb/core/gb_console.*) registered for .gb, palettes (green/grey/Pocket), LCD ghosting, optional dmg_boot.bin, .sav with the MBC3 clock footer (VBA-M/BGB/mGBA layout). dmg-acid2 pixel-perfect; mooneye 92 (10 of the 12 PPU tests, after reading the tests' sources with the user's OK); blargg halt_bug, mbc3-tester, rtc3test (all 3) by screenshot; mealybug 1 of 24; determinism_test with 3 GB ROMs. See "Game Boy: the PPU (M30)". **Not yet run on Windows; no commercial game tried here** |
| 31. DMG APU | done; user-verified on Windows (ctest, listening); the user on Windows: the sound "seems to be working perfectly", and the 7 tests that failed with the M30 zip (the misplaced screenshot tests) pass. Here: gb/core/apu.* (2 squares + sweep, wave, noise, frame sequencer from DIV bit 4, every quirk blargg checks), GbConsole sound at 48 kHz; blargg dmg_sound 12/12 + the combined ROM by screenshot; a 440 Hz pitch check; the games' openings recorded to WAV for the user to listen to. See "Game Boy: the APU (M31)". **Not yet heard on Windows** |
| 32. Game Boy Color | done here: double speed, WRAM/VRAM banks, general and H-blank DMA, KEY0/KEY1/RP/SVBK/FF72-75, the CGB PPU (palette RAM, BG attributes, OAM-order and BG-priority rules, compatibility mode), the CGB APU differences (PCM12/34, wave RAM, lengths at power-off), system "gbc" (.gbc and every game with the Color flag), colour correction (on by default), colourising DMG games through cgb_boot.bin (off by default; disabled in Settings without the file). cgb-acid2 pixel-perfect, cgb-acid-hell 2 pixels off, blargg cpu_instrs/instr_timing/interrupt_time/halt_bug/cgb_sound (+12 singles) on the CGB, mooneye's 5 CGB tests, 9 SameSuite tests, mealybug 1 (CGB). See "Game Boy: the Color (M32)". The user on Windows played Link's Awakening DX and others: Chomp's chain and the HUD flickered oddly (HUD when the screen scrolls sideways), faint repeated pops in all games' music. Fixed after: the STAT write bug ran on the CGB too (spurious STAT interrupts: the likely cause of both flickers, unconfirmed without the ROM), line 0's mode-0 STAT source, HDMA stop; the pops (the DACs' DC steps, now a "clean" output by default). The user's boot ROMs now in gb/tests/firmware (boot tests + a colourised Link's Awakening) |
| 33. Around the Game Boy core | done here: RetroAchievements memory maps for "gb"/"gbc", Game Genie and GameShark codes, box art for dual-mode games filed under Game Boy, the controls page's Game Boy, recordings checked on Pokemon Crystal, core_bench. See "Game Boy: around the core (M33)". User-verified on Windows ("works really well") |
| 34. Compatibility and v0.6.0 | the user on Windows: Link's Awakening, DX, Oracle of Ages, Pokemon Red and Crystal, "nothing looks wrong". Done here: realistic LCD ghosting, PCM12/34 fixed, square/noise start delays, gb_fuzz_test, save-state checksums, release files. See "Game Boy: compatibility (M34)". **v0.6.0-alpha prepared, to be tagged by the user** |
| 35. The visual overhaul (v0.7.0) | the user on Windows: "deeply satisfied with the overall design". Reported and fixed here: the achievements window without a game, gamepads lost after a menu entry opened a dialog, the stuttering mouse pointer (confirmed smooth: variable refresh rate), hover colours in the bar, drop-downs and the mods window with a gamepad. The user gave the console pictures. See "The interface (M35)" |
| 36. The Super Game Boy (gb/core/sgb.*, icd2.*, super_game_boy.*) | done; the user on Windows: "works really well". Nukora's own version (packets, palettes, attributes, borders, masks, 4 players, both clocks; mooneye's and SameSuite's SGB tests on each model), and the real one: both programs, from the user's dumps, on the SNES core with the Game Boy behind its chip (start, sounds, menu, built-in borders and palettes, SOUND, DATA_SND + JUMP). See "Super Game Boy (M36)" |
| 37. Screen effects (frontend/qt/screen_effect.*, shaders/) | done here (OpenGL, Qt 6.4 and 6.12.1), seen by the user on Windows: a TV and a handheld look, each off, light, standard or strong. See "Screen effects (M37)" |
| 38. Race mode and the controller display (frontend/race.*, frontend/qt/race.*, Race*.qml, ControllerView.qml) | done here, not yet tried by the user. See "Race mode (M38)" |
| 27. ST010/ST011 (snes/core/upd7725: the uPD96050) | done in the sandbox with the user's st010.rom/st011.rom (52 KiB each; sha1 6472828403de... / fecbae2cec76..., in snes/tests/firmware here, never zipped): ST010's multiply command runs on the real firmware, ST011 reaches its command loop; snes_st01x_test. Not yet run on F1 ROC II or Morita Shougi. ST018 (ARM, one game): left out until someone asks |
| 26. CX4 (snes/core/cx4) | the user: Mega Man X2 and X3 "work really nicely", no graphical bugs or wrong 3D. Here: runs Mega Man X2 (the user's ROM, in snes/tests/roms/games here, never zipped): its boot self-test, the intro, the title's 3D wireframe X, the intro stage and its boss; snes_game_mega_man_x2 (when the ROM and cx4.rom are there) and snes_cx4_test. The first version (written from memory) failed the game's "IMMEDIATE REGISTER" test: HALT and the compare opcodes were misplaced; then checked line by line against bsnes' HG51B and hitachidsp sources (read as documentation) |
| 25. OBC-1 (snes/core/obc1) | the user: Metal Combat "ran well" (a stagger in one transition: maybe the game). Done: its 8 KiB RAM at $6000, sprite ports, packed high bits; snes_obc1_test |
| 24. SPC7110 (snes/core/spc7110) | runs Tengai Makyou Zero (the user's ROM, in snes/tests/roms/games, never zipped): the cartridge's own SPC7110 CHECK PROGRAM passes every line (registers, RAM buses, data port, MUL, DIV, decompression length, data port with offset and step, RTC TIME), then the backup set-up, the intro and title art (decompressed) and the clock-setting screen; snes_game_tengai_makyou_zero (when the ROM is there) and snes_spc7110_test. Cross-checked (sandbox only, with the user's OK; not part of Nukora) against snes9x's spc7110dec, the 2008 decoder by byuu and neviksti: 3000 random streams in all three modes, 6.06 M bytes, identical (a deliberately offset run differs at once) |
| 23. S-DD1 (snes/core/sdd1) | done in the sandbox: bank windows, DMA watching, the decompressor (Andreas Naive's algorithm); snes_sdd1_test. the user: Star Ocean "works really well"; the cross-check against snes9x's decompressor: 4000 streams, every header, 4.2 M bytes, no difference |
| Windows ctest after M22 | all 286 pass (fewer than here: undisbeliever's ROMs, built here and never zipped, and snes_dsp1_test, which wants dsp1b.rom in snes/tests/firmware/) |
| 22. SA-1 (snes/core/sa1) | the user: "works like a charm". Earlier: done in the sandbox: the SA-1 CPU (the same W65816 core) at 10.74 MHz, I-RAM, BW-RAM (windows and the 2/4-bpp bitmap), Super MMC, arithmetic, variable-length bits, timer, DMA, character conversion types 1 and 2, interrupts both ways, save states; snes_sa1_test. No SA-1 test ROMs or games here: **not yet run on a real SA-1 game** |
| After M21 (DSP works; "no box art for Star Fox (USA) (Rev 2)") | libretro-thumbnails keeps some revisions as git symbolic links, which raw GitHub serves as the 20-byte name of the target: Metadata now follows such a link (up to 3) |
| 21. DSP-1 to DSP-4 (snes/core/upd7725) | the user: "works as expected". Earlier: done in the sandbox with the user's dsp1b.rom: the DSP-1's own firmware multiplies (5 cases incl. negatives), gives sin/cos of 0/45/90/180 degrees and the radius exactly, on all three board maps, across a save state; firmware looked up in <data>/firmware; **not yet run on Windows** |
| After M20 (Star Fox played fine; no box art) | box art also by title when the database does not know the file's contents (GoodTools names, other dumps), preferring the file's region; library schema 5 asks again for games that had none |
| 20. Super FX (snes/core/gsu) | the user played Star Fox: no issues (its slowdown is the game's). Earlier: | done in the sandbox: all 31 of PeterLemon's GSU instruction tests pass, his 27 GSU graphics demos match his screenshots (one screenshot off by 2 lines, see M20), snes_gsu_test; **not yet run on Windows** (no Super FX game here) |
| 19. SNES compatibility | done in the sandbox: the user's A Link to the Past and Super Mario World play without issue; SNES Game Genie; CGRAM/OAM accesses while the PPU draws go where it reads; no sprites on the line(s) after the display is switched on mid-frame; diagnostics (nukora.log) and battery saves on their own thread; **not yet run on Windows** |
| 18. SNES picture + frontend (snes/core/ppu_render, snes_console) | the user played A Link to the Past to the first heart container: fine apart from a one-second freeze (first enemy hit) and the Lamp achievement not unlocking (not a bug: per its comments it needs Zelda's cell chest opened and no chest before it; the freeze is under watch with nukora.log). Done in the sandbox: all BG modes 0-7 (incl. Mode 7, EXTBG, hires 5/6, pseudo-hires, interlace, mosaic, offset-per-tile), sprites with both limits, windows, colour math, brightness, mid-line catch-up; Console adapter (48 kHz audio, 12 buttons, .srm, states, PAR cheats, region option, RA console 3); PeterLemon's PPU demos pixel-identical to his screenshots; **not yet run on Windows** |
| Later polish: debugger views, config file, PNG screenshots | not started |

The user's target architecture (Whiteboard "Nukora architecture and roadmap"):
Qt 6 Quick/QML shell -> library manager + integrations -> emulation host
(own thread) -> common emulator interface -> cores (NES, test console, SNES,
N64). Decisions agreed in the M9->M10 discussion: cores stay headless (no SDL in
a core); the game is drawn inside Qt Quick (scene-graph texture), SDL kept only
for gamepads and audio; no separate SDL window next to Qt; games identified by
hash; metadata owned by the library; IPS/BPS applied at load.

M5's exit criterion ("SMB / Donkey Kong playable") cannot be checked without
commercial ROMs; it needs a homebrew/demo ROM run on the user's machine.

## Tests (434 in ctest here with every ROM folder, both SingleStepTests suites and the Qt shell)
- M18 added: `snes_ppu_test` (hand-made scenes, pixel by pixel: tiles,
  palettes, flips, the one-line offset, 16x16 tiles and 64-wide maps, BG3
  priority, sprites (sizes, flips, X wrap, OAM order over priority, OAMADD
  rotation), range/time over in vblank, windows (AND/XOR/invert), colour
  math (add/sub/half/sub screen/clip/prevent), brightness, forced blank,
  mosaic, offset-per-tile, Mode 7 (identity, outside, flip), hires + interlace,
  a mid-line write by a real H/V IRQ, save states; prints a speed);
  `snes_console_test` (the stereo resampler's pitch/level/rate scale, load and
  refuse, coprocessor carts refused by chip name, 48000 samples/s, inputs,
  .srm, states incl. another game's and a cut one, read patches through the
  FastROM mirror, region option, the registry); `snes_ppu_<demo>` x18
  (snes_frame_check: PeterLemon's PPU demos and his Monster Farm Jump title
  after N frames against a CRC; the pictures were first compared with his own
  screenshots: 0 differing pixels, except two whose references are resized or
  use another colour conversion); cheats_test's SNES block; qt_shell_test's
  SNES block (a .sfc opens in the SNES core, 256x224 at 8:7); network_test
  (requests off the caller's thread, answers on it, none after it is gone);
  ppu_render_test's no-sprite-limit block; cartridge_test's option checks.
- M12 added: `game_title_test` (file names -> titles and tags), host_test's
  data-folder block (saves/states/screenshots per system, import by copy, once,
  a non-ASCII folder end to end), `library_test` (Qt, no window: scan, header
  skipped in hashes, duplicates as one game, renames keep play time, missing
  files and offline/removed folders, opened files, favorites, hidden, search,
  sort, snapshots as new URLs, texts, a scan cancelled by destruction),
  qt_shell_test's library block (the real window: empty state, Enter plays,
  game keys off in the library, F5 into states/nes/, Ctrl+L back, play time and
  a 256x240 snapshot, replay after close, settings remembered, Ctrl+F search,
  Esc clears). Its Enter-to-play mutation is killed.
- M11 added: `sdl_io_test` (SdlAudio open/queue/clear/reopen and SdlGamepads
  against real SDL with the dummy audio driver), `qt_shell_test` (the real
  Main.qml + Backend headless: offscreen platform, software scene graph; a game
  loaded, the window grabbed and every sampled NES pixel compared exactly with
  the emulator's frame at 3x; picture_rect() maths incl. 150% screens; Qt key
  mapping incl. Right Shift; keys through the view, focus loss, Tab
  fast-forward, shortcuts 1-4/F5/F8/M/P, the error path). Its mutations
  (linear filtering, no re-upload, dropped key-up) are all killed.
- M10 added: patch (CRC32 check value, IPS records/RLE/growth/truncation/damage,
  BPS all four commands incl. overlapping target copy, negative offsets,
  multi-byte numbers, every checksum), common (state-file round trip, thumbnail
  from the display size, damage; registry signature > extension > nothing, ties
  to the first), testcore (the test console through the interface only),
  host (the App with the real registry and both cores: detection, switching
  systems and audio rates, pacing at 50 Hz, core options, hi-res display size,
  analog input, two save files, states across systems, patches, threaded mode),
  emu_thread (inline determinism; real thread: whole frames only, calls run on
  the worker between frames, pacing). ThreadSanitizer: clean on emu_thread_test
  and host_test (run by hand: g++ -fsanitize=thread ...).
- 18 unit-test programs: archive, resampler (sample counts, DC gain, pass band,
  >60 dB rejection of tones that would alias), cartridge (incl. battery RAM via the Console
  interface), mapper (every mapper's banking, mirroring, RAM enable/protect, IRQ
  counters, CHR latches, bus conflicts; plus a save-state round trip of every
  mapper, saved mid-count / with an IRQ pending), cpu (interrupts, DMA, NMI), ppu
  (registers, timing, VRAM, open-bus decay, sprite-fetch dots on the PPU address
  bus), ppu_render (pixel-exact: scrolling,
  attributes, sprites, flips, priority, 8x16, 8-sprite limit, sprite 0), apu
  (frame sequencer, length counters; pulse pitch/duty/phase/sweep incl. muting
  and the reload flag; envelopes; triangle linear counter; noise LFSR lengths in
  both modes; DMC output unit, reader, IRQ, looping, address wrap; the DMC stall
  through a real CPU on both cycle parities; mixer formulas; output path: pitch
  of a 440 Hz square, DC removal, 48 kHz rate, rate scale; save-state round trip),
  controller (shift-register protocol, strobe, open-bus bits, real 6502 code
  reading $4016), and the frontend: frame_pacer, input_map, bmp, app (a scripted
  fake Platform + a real Nes: keypress -> controller -> LDA $4016, pause,
  fast-forward, reset, save/load state, slots, screenshots, drag-and-drop, errors,
  battery saves: read at load, written after a second of play / on quit / on ROM
  switch / on destruction, wrong-size file ignored; sound: priming, rate control
  both ways, dropping a stale queue, silence while paused / fast-forwarding /
  muted, M key, --mute, no audio device).
- nestest trace comparison (`nestest_runner`), nestest files are in the repo.
- blargg ROMs, NOT redistributed (git-ignored). Put the .nes files, flat, in:
  `nes/tests/roms/blargg/`  (suite v1: instr_test-v5 singles, instr_timing, cpu_interrupts_v2 singles; 23 ROMs)
  `nes/tests/roms/blargg2/` (suite v2: ppu_vbl_nmi 10, vbl_nmi_timing 7, sprite_hit_tests 11, oam_read, ppu_open_bus; 30 ROMs)
  `nes/tests/roms/blargg3/` (mmc3_test: 1-clocking .. 6-MMC6; 7 ROMs, mapper 4)
  `nes/tests/roms/holymapperel/` (Damian Yerrick's Holy Mapperel `testroms/`: 40 ROMs, M*.nes)
  `nes/tests/roms/blargg4/<suite>/` (M9: one subfolder per nes-test-roms suite,
    rom_singles flattened into it; 45 tests): apu_reset 6, apu_test 8,
    blargg_ppu_tests_2005.09.15b 5, cpu_dummy_reads 1, cpu_dummy_writes 2,
    cpu_exec_space 2, cpu_reset 2, dmc_dma_during_read4 5, instr_misc 4,
    oam_stress 1, ppu_read_buffer 1, read_joy3 thorough_test 1,
    sprdma_and_dmc_dma 2, sprite_overflow_tests 5.
    Not registered, on purpose: dmc_tests/* (they play sounds to be judged by
    ear; no machine-readable result), read_joy3 count_errors* (they only count
    DMC/controller conflicts, which hardware has too), read_joy3 test_buttons
    (interactive). ppu_sprite_hit (newer format) was not in the user's copy.
  Tests are skipped if the folders are missing.
- Result protocols: $6000 (blargg_runner); "Passed"/"Failed" on screen
  (screen_runner); a result code or CRC on screen: screen_runner --expect TEXT
  (repeatable: any one passes). Accepted values come from each ROM's readme or
  source: the 2005 PPU tests print "$01"; dma_2007_read accepts 159A7A8F or
  5E3DF9C4 and double_2007_read 85CFD627/F018C287/440EF923/E52F41A5 (the right
  one depends on the console's CPU/PPU alignment). sprdma_and_dmc_dma has no
  readme in the collection; its hardware tables (published by two independent
  emulator projects, identical): 527 528 527 528 527 526 525 526 525 526 525 526
  525 526 525 526 and (_512) 525 526 525 526 524 525 526 527 527 528 526 527 527
  528 527 528. Nukora matches both row for row.
- MMC3 revisions: 1-5 and 5-MMC3 test the newer (rev B) IRQ behaviour, the default.
  6-MMC3_alt and 6-MMC6 need the original behaviour: `blargg_runner --mmc3-alt`
  (sets `MapperOptions::mmc3_old_irq`). Each revision fails the other's ROMs; expected.
- `holymapperel_runner`: the ROMs print a report on screen (same nametable scraper
  as screen_runner, `nes/tests/screen_text.h`; tiles 1-26 = A-Z). Expectations come
  from the FILE NAME, which encodes the board:
  `M<mapper>[.<submapper>]_P<prg>K[_C<chr rom>K|_CR<chr ram>K][_S<save>K|_W<work ram>K][_V|_H...]`.
  Checks: mapper number line, "<prg>K PRG ROM", "PRG RAM OK" (or "MISSING" when the
  name has no _S/_W), "CHR ROM OK"/"CHR RAM OK", "DETAILED TEST RESULT: 0000".
  CMake names the tests with NAME_WLE (not NAME_WE: `M78.3_...` contains a dot).
- `blargg_runner`: the $6000 protocol (incl. the $81 delayed-reset case).
- `screen_runner`: the 2005-era ROMs (vbl_nmi_timing, sprite_hit_tests) report on
  screen; it scrapes ASCII tile indices out of nametable 0 (no rendering needed),
  stops at "passed"/"failed". `--ppm out.ppm` dumps the last complete frame.
- Mutation testing is how tests were validated: break the code on purpose, make
  sure a test fails. Repeat this for any new feature. (It found several weak
  tests so far: DMA parity, vertical wrap, fine X, palette-read decay timing.)
  M10: 42 mutants (patching, registry, state files, NES port, input mapper,
  App, emulation thread): all killed after adding tests for BPS SourceRead
  position / negative offsets / multi-byte numbers / which check rejects, a
  registry tie, and "threaded mode really is active after a (failed) load".
  M9: 21 mutants of the accuracy fixes: 16 killed by unit tests, 4 more only by
  the M9 ROMs (DMC-inside-OAM-DMA arbitration, halted-read side effects, the
  overflow scan's step cost), 1 equivalent (overflow_dot_'s fire-once reset is
  redundant with the reset at dot 65; kept as a guard). The overflow delay
  passes 3.Timing for 0-3 dots; the chosen 1 is the hardware's write half.
  M8: 72 audio mutants (APU units, DMC, mixer, filters, resampler, CPU stall,
  App audio logic) against the unit tests: all killed except 2 equivalent ones
  (noise output from LFSR bit 1 = the same sequence one step later; the FIR
  normalization changes DC gain by 0.009%). It found: untested sequencer
  direction/phase, sweep reload flag and shift 0, envelope divider reload, the
  5-step immediate quarter clock, triangle control reload, the noise long-mode
  length and envelope, the DMC 126 ceiling, and two broken tests (a save-state
  test that silenced the channels it meant to compare; a stall test that
  accepted 3 or 4 instead of pinning both parities).
  M7: 72 mapper/PPU mutants + 9 battery-save mutants against the unit tests alone
  (no ROMs): all killed except one equivalent mutant (MMC3 `irq_reload_` in the
  rev B path; commented in mmc3.cpp). It found: untested high bank bits on
  AxROM/Color Dreams/GxROM, MMC1 reset(), MMC2 exact-row latch, FME-7 counter
  bytes/enable/RAM write-protect/$6000 ROM bits, a save-state check that missed
  CHR RAM and IRQ state, no unit test of sprite-fetch dots, and dead code.

## Timing model decisions (all calibrated/verified against blargg ROMs; change with care)
- One CPU cycle = begin (cycles++, APU tick, N PPU dots) -> bus access -> end
  (remaining 3-N dots, NMI edge sampling). **N = 2 for reads, 3 for writes**
  (`Bus::kPpuDotsBeforeRead/Write`). The CPU/PPU phase is not specified anywhere:
  36 combinations of (read dots, write dots, extra NMI hold) were swept against
  25 ROMs; only (2,3,no hold) passed all 25 (next best 24). The $2002/NMI
  suppression window falls out of this; there is no separate NMI hold.
- $2002 read exactly one dot before VBL is set (state scanline 241, dot 1)
  suppresses the flag for that frame. NMI edge is detected by the CPU at the end
  of each cycle.
- $4017 write takes effect after 4 CPU cycles if the cycle count is odd, else 3
  (the opposite fails 4-irq_and_dma).
- Interrupt poll: inputs captured at the start of each cycle. A taken,
  non-page-crossing branch uses the poll from the end of its *first* cycle
  (5-branch_delays_irq). BRK, like hardware interrupts, always lets the first
  handler instruction run. The NMI-hijack vector is chosen after the PC pushes,
  before the status push (2-nmi_and_brk).
- DMA unit (`Cpu::run_dma`, M9; nesdev wiki "DMA"): OAM DMA and DMC fetches
  halt the CPU at its next READ cycle (writes cannot be halted); every halted
  cycle repeats that read with its side effects. Get cycles = even cycle index
  (`Bus::cycles()` before the cycle begins), put = odd. OAM: halt, align if
  needed, 256 get/put pairs (513/514). DMC: halt, dummy, align if needed, get.
  A DMC reload (buffer emptied) is due on the next put cycle -> 4 cycles; a load
  ($4015 enable, empty buffer) on the get cycle among the 3rd/4th after the
  write -> 3 cycles. Inside OAM DMA the OAM cycles pay off the DMC's halt and
  dummy, its get displaces an OAM get, OAM realigns: usually +2 (+1 / +3 at the
  very end, which falls out of the loop). The writing instruction's interrupt
  poll stands; DMA runs before an interrupt sequence's first read.
- DMC timer runs on APU cycles (every other CPU cycle, like pulse/noise), so
  its fetches land on a fixed parity.
- Controller ports: the 4021 is clocked when the read enable is released, so a
  run of reads on consecutive cycles (DMA halt cycles on `LDA $4016`) sees one
  bit and costs one clock (dma_4016_read: exactly one extra bit). Implemented as
  an owed shift applied before the port's next separate read; a strobe clears it.
- $2007 reads less than 6 dots after the previous effective one (consecutive
  CPU cycles, e.g. `LDA $20F7,X` page-cross dummy + real read) are ignored and
  return the open-bus latch. Hardware varies with CPU/PPU alignment; this is one
  of its documented outcomes and keeps DMC-halt reads 6 dots apart effective.
- PPU position starts at (0,0) at power-on; the 7 reset cycles put it at (0,21),
  matching nestest.log's PPU column (read from the real PPU).
- PPU open-bus latch: per-bit refresh; a bit refreshed with 1 decays ~600 ms
  later (3,221,591 dots). $2002 drives bits 7-5, $2004 all, $2007 palette bits 5-0.

## Renderer (nes/core/ppu.cpp)
- Per-dot background pipeline (16-bit shifters, fetches at the hardware dots,
  coarse-X/fine-Y increments, t->v copies at 257 and 261/280-304), odd-frame skip.
- Sprites: evaluation in ONE step at dot 65 (incl. the buggy overflow scan), but
  the overflow flag is raised at the dot the hardware's scan gets there: 2 dots
  per entry checked, 6 more per in-range entry copied, +1 (write half): e.g. 9
  sprites on a line -> dot 130. 8 output units, lowest slot wins. Fetches in dots 257-320 are
  at their hardware dots, through the real pattern-table read path: each 8-dot
  slot = garbage NT fetches at +0 and +2, pattern low at +4, high at +6
  (`fetch_sprite_low/high`, state `sprite_addr_`/`sprite_lo_` is saved). So the
  first A12 rise of a line (sprites at $1000) is at dot 261. Empty slots fetch
  tile $FF. This exact timing is what makes mmc3_test 4-scanline_timing pass.
- Every address the PPU puts on its bus below $3F00 is reported to mappers that
  ask for it (`Mapper::ppu_address`), including the $2006/$2007 address after its
  post-increment (needed by mmc3_test 3-A12_clocking).
- Sprite 0 hit is raised at the dot where the pixel is produced.
- Palette: `nes/core/palette.h`, 512 entries (64 colours x 8 emphasis states),
  GENERATED by `tools/gen_palette.py` from the 2C02's measured composite-signal
  voltages (nesdev wiki "NTSC video"), decoded as YIQ by an ideal TV: phase offset
  3.9/12 cycle, chroma gain 1.5 (agrees with the Nestopia-YUV/Mesen-default palette
  within a few RGB steps), no gamma correction. Greys: $00 = 0x666666,
  $10 = 0xAEAEAE, $20 = white. The pre-M7.1 table (0x545454 / 0x989698 / 0xECEEEC
  greys) made every game look too dark: the user noticed it against another
  emulator. Emphasis (PPUMASK bits 5-7) and greyscale are implemented. A palette
  choice in the frontend is still a TODO.

## Frontend (frontend/)
- `frontend/*.cpp` is SDL- and Qt-free and fully tested. `Session` (session.*,
  M11) is a game being played, independent of any UI: core choice through the
  registry, patches, battery saves per persistent region, save states,
  screenshots, sound pumping with rate control, fast-forward x4, pause, core
  options and (optionally) the EmulationThread; it reports via on_message /
  on_error (possibly from the worker thread). It writes to an `AudioOutput`
  (audio_output.h; must be thread-safe). `App` is the SDL program's loop over a
  Session: events, hotkeys, title, presentation, pacing, slot. Also
  `InputMapper` (keys and pads -> Roles; keyboard and pad 0 -> port 0, pad N ->
  port N; opposite directions cancel; analog axes; a centred stick follows the
  D-pad), `FramePacer` (bounded catch-up), `EmulationThread`, `write_bmp`,
  `cores.cpp` (the one place listing every core). `Platform` (events incl.
  PadAxis, present(VideoFrame), clock, sleep, title, fullscreen, errors) is an
  AudioOutput too.
- `frontend/sdl/`: `SdlAudio` (queue API, no window) and `SdlGamepads` (game
  controller API, no window; `poll()` pumps SDL's queue itself, `translate()`
  for a program that pumps it) form the library `nukora_sdl_io`, shared by both
  programs. SdlGamepads tells SDL not to install signal handlers when there is
  no SDL video (else Ctrl+C would become an unread SDL_QUIT). `SdlPlatform` +
  `main.cpp` are the SDL program (`nukora`, `-DNUKORA_BUILD_FRONTEND=ON`).
- `frontend/qt/` (M11, `-DNUKORA_BUILD_QT=ON`, program `nukora-qt`): a static QML
  module "Nukora" (library `nukora_qt_ui`, imported with Q_IMPORT_QML_PLUGIN) with
  `Backend` (QObject over a threaded Session; a 2 ms PreciseTimer polls SDL
  pads, pushes input, runs upkeep; new frames are fetched as soon as the
  worker reports them (Session::on_frame, queued to the GUI thread); session
  messages are re-posted to the GUI thread; **display sync**, below), `EmulatorView` (QQuickItem: the
  frame becomes a texture via createTextureFromImage + QSGImageNode, nearest
  filtering, rect from `picture_rect()`: centred, display shape, whole
  *physical* pixels unless integerScale is off; it holds the keyboard focus and
  feeds game keys to the Backend), `qt_keys.h` (Qt key -> Key; Right Shift
  told apart by native scan code: 0x36 Windows, 62 X11, 0x3C macOS VK), and
  `Main.qml` (ApplicationWindow, menus that show their keys, window-wide
  Shortcuts for the hotkeys, DropArea, FileDialog, MessageDialog for errors,
  toasts, Controls/About dialogs; the custom menu items strip the `&`
  mnemonic markers that the standard items hide). Style: Fusion unless QT_QUICK_CONTROLS_STYLE
  is set. QML is compiled at start-up (NO_CACHEGEN): qmlcachegen's C++ trips
  -Wshadow. Pads are ignored while the window is inactive; focus loss releases
  everything. Only APIs present in Qt 6.4 (the sandbox) and 6.12 (the user's).
  Windows: windeployqt runs after each build of nukora_qt; the test is built into
  its own folder (frontend/qt/tests/<config>) and gets Qt's bin folder on PATH via
  ENVIRONMENT_MODIFICATION. (In nukora-qt's folder it picked up windeployqt's
  trimmed Qt: "Could not find the Qt platform plugin offscreen".)
- Bindings: keyboard arrows/WASD, X=A, Z=B, V=X, C=Y, Q=L, E=R, Return=Start,
  RShift=Select. Pad by position: South=B, East=A, West=Y, North=X (SNES
  layout), shoulders L/R, triggers L2/R2 (> 8000), stick clicks L3/R3. The NES
  pad takes A from {A, X} and B from {B, Y}, so all four face buttons work as
  before M10.
- Threaded mode (`--threaded`, experimental, off by default): the console runs
  on an EmulationThread paced at its frame rate; the UI thread handles events,
  pushes input, presents the newest frame from a triple buffer. Everything that
  touches the console goes through EmulationThread::call() (runs on the worker
  between frames; inline when no worker). Loading stops the worker, loads, and
  restarts it. Audio is pumped on the worker. This is the model Qt will use.
- Display sync fix (user: SMB dropped to a steady 44-46 fps on a 180 Hz screen
  after taking damage, until alt-tab): ticks were counted per present,
  assuming one refresh each; presenting 3 of every 4 refreshes (135/s) gave
  135 / 3 = 45 fps. Now frames_for_vsync() takes the refreshes that really
  passed (dt x Hz, snapped to whole refreshes within 0.25), so missed ones are
  caught up (at most 3 frames per present); and if presents keep missing
  refreshes (mean interval > 1.5 refreshes) sync steps aside for the clock,
  coming back when they follow the screen again (not latched).
- Packaging: the zips used to be dated +3 hours (touch -d '+3 hours'), which
  made every VS project re-run CMake during builds (inputs newer than the stamp)
  and, with --parallel, run it concurrently: the user's MSB8066 / Qt
  configure_file error even from a fresh build/. Zips now keep real times.
- MSB8066 "Custom build for frontend/qt/CMakeLists.txt" + a Qt 6.12
  configure_file error (QtPublicWindowsHelpers.cmake:120, the per-exe manifest)
  when the user built with --parallel over an existing build/ after the
  CMakeLists changed: VS projects re-ran CMake concurrently (the log shows one
  failed and one successful re-run). Remedy: configure first, then build;
  a second build gets past it. (Diagnosed from the log; not reproducible here.)
- Build time (user: 10-20 min on Windows): the VS generator built one project at
  a time and one file at a time; ~450 files (SDL's ~300 from source). Now /MP
  (top-level add_compile_options, before SDL and rcheevos are added, so they
  get it too) and `--parallel` in the instructions; NUKORA_BUILD_TESTS=OFF skips
  every test program. A tests-off build of both programs takes 45 s on the
  sandbox's 2 cores (installed SDL). Rebuilding no longer needs a fresh build/.
- Controls drawings (third set, from the user, Wikimedia Commons):
  "Nes controller.svg" by Fant0men (CC BY-SA 3.0) and "SNES controller.svg"
  by Open Clip Art user DhulKarnain, uploaded by Drilnoth (CC0). Cleaned by a
  one-off script into frontend/qt/art/ (NES: Nintendo logo and Illustrator's
  private data removed; SNES: cropped, Inkscape flowRoot text turned into SVG
  text, which Qt SVG cannot draw otherwise); each file says where it is from,
  its licence and the changes in a comment. BY-SA covers the changed NES
  drawing (the file), not the code: nothing is derived from it but button
  coordinates. Credited in Help > Credits. ControllerMap.qml shows them as
  Images (Qt SVG, so Qt6::Svg is linked: windeployqt then ships the SVG image
  plugin) with a per-controller table: button centre in the drawing's
  coordinates, highlight size, box side (top/bottom/left) and position. The
  Controls page picks NES or SNES (the running game's console at first).
  Earlier drawings (Alex Martynov's, Nukora's own) are gone.
- M13 follow-up (user's visual requests):
  - Settings say less: short labels, explanations moved to tooltips; Controls
    is ControllerMap.qml, the controller drawing (now the Commons ones, above)
    with each button's binding in a box joined to it
    (Keyboard/Gamepad tabs, × clears, "All buttons" shows the full list);
    pad buttons get short names (pad_button_short). Property names in a
    Control must not collide with Control's own (left/right/... are FINAL).
  - Icon: frontend/qt/icons/nukora.png (window icon, a QML module resource) and
    nukora.ico (the .exe, via nukora.rc on Windows), both made by
    tools/make_icon.py from any square PNG; the current one is a stand-in "N".
  - Unlock card (AchievementCard.qml): badge, title, description, points, top
    right for 5 s, queued; Achievements::unlocked(...) replaces the toast.
    Badges are files in <data>/badges/ (see "Achievement badges as local
    files"; the earlier shared disk cache was unsafe and is gone).
  - Screenshots page (screenshots.*, ScreenshotsPage.qml): every PNG/BMP under
    <data>/screenshots/, newest first, any system; viewer with Copy (clipboard),
    Show in folder, Delete (only inside the screenshots folder). The window
    shows Library | Screenshots tabs whenever no game runs.
  - Screenshots as shown (after v0.5.0, for the website's carousel): the
    EmulatorView reports its picture size in device pixels and its filtering
    to Backend::setShownPicture; with screenshotsAsShown (setting
    video/screenshotsAsShown, default on) the backend passes them to
    Session::set_screenshot_size, and do_screenshot resizes the frame with
    frontend/image_scale (nearest = the GPU's Nearest sampling, smooth = its
    Linear, edges clamped). Done in software from the frame, not by grabbing
    the window, so no overlay (FPS, messages) gets in. A size smaller than the
    console's display size (a tiny window) keeps the console's size. The SDL
    program keeps the console's size.
  - Achievements in the library: schema 4 table ra_achievements (each game's
    list as last seen in play: badges, unlocked, unlock time), kept by the
    Backend on every progress change; rows show the 5 newest badges + "+n";
    right-click "Achievements..." opens the stored list (no game, offline).
- M13 stages 2-4:
  - Names and box art (frontend/qt/metadata.*): libretro-database's No-Intro DAT
    per system (raw.githubusercontent.com/libretro/libretro-database/master/
    metadat/no-intro/<System>.dat, ~3 MB for the NES, cached 90 days in
    <data>/databases/). Its ".unh" entries carry the SHA-1 of the headerless
    data = the library's hash, so games are named exactly (games.db_name,
    schema 2; titles come from db_name when known). Box art from
    thumbnails.libretro.com/<System>/Named_Boxarts/<name>.png, else the same
    files at raw.githubusercontent.com/libretro-thumbnails/<System with _>/master/...
    (thumbnails.libretro.com is blocked in the sandbox; the GitHub copy and the
    DAT were verified live). Name = db_name else file stem; &*/:`<>?\|" -> _.
    Saved as <data>/boxart/<hash>.png (boxart_state 1), none found -> state 2,
    retried after 30 days; network failures are retried at the next start.
    4 downloads at a time, debounced after library changes; off with the
    "library/downloadArt" setting. Tests use file:// folders as servers.
  - Cheats (frontend/cheats.*): Game Genie (6/8 letters, decoded per the
    nesdev wiki; SXIOPO = $91D9:AD) -> Console::set_read_patches (NES: Bus::read
    on $4020+, an empty vector costs one check); "AAAA:VV" -> RAM write after
    every frame when the address is in a mapped region (generic), else a read
    patch; "AAAA?CC:VV" read patch with compare. Session::set_cheats; a load
    clears them; the Backend re-applies the library's enabled cheats per game
    (cheats table, schema 3) at load and on every change.
  - Mods: IPS/BPS copied to <data>/mods/<hash>/, mods table (enabled,
    position); Session::set_load_patches applies them in order after the
    beside-the-game patch; the Mods dialog offers a restart.
  - RetroAchievements (frontend/qt/achievements.*): rcheevos v12.5.0 via
    FetchContent (or NUKORA_RCHEEVOS_DIR), built as a C library from src/*.c,
    rapi, rcheevos, rhash (not rc_libretro.c), RC_CLIENT_SUPPORTS_HASH.
    Softcore only (hardcore off: the server downgrades unknown clients, and
    approval needs 6+ months public, a privacy policy, a unique user agent
    "Nukora/x.y.z (OS ver) nes/x.y.z" + rcheevos' clause). Memory: the core's
    mapped regions, NES RAM mirrored below $2000, unmapped reads 0; background
    memory reads off, so rc_client finishes loading a game during a frame.
    doFrame per emulated frame via Session::each_frame (EmulationThread's
    per-frame hook, fast-forward frames included); server calls from the
    emulation thread are posted to the GUI thread (QNetworkAccessManager); no
    HTTP answer -> RETRYABLE_CLIENT_ERROR. Events -> toasts. Login token (not
    the password) in settings.ini (achievements/user, /token); an expired or
    invalid token is dropped. Off while mods (or a beside patch) change the
    game; reset and state loads call rc_client_reset; rc_client_idle each
    second while paused. achievements_test runs a fake server (rcheevos' JSON
    forms) against the real NES core: unlock at RAM $10 = 90, reported h=0.
- M13 stage 1: `png.*` (no dependency: deflate with LZ77 hash chains + fixed
  Huffman codes, per-row best PNG filter; NES shots ~3-15 KB), verified in
  png_test by an independent inflate written from RFC 1951 and by QImage.
  `keys.h` lists every key/pad button once (X-macro ENTRY(enumerator, label);
  never name the macro parameter X: the key X would be substituted) with ids
  for the settings file. `Bindings` (input_map.h): per button role, keyboard
  keys (port 0) and pad buttons (all pads); text "Role=Key,Key|Button;..." that
  falls back to defaults for missing roles and skips unknown names. Qt
  translates Qt keys as printed (AZERTY "A" binds as A; Ctrl/Alt/Shift
  sides by native code per OS), SDL by HID scan code (physical). Backend's
  capture: a qApp event filter during capture (keys before items and
  dialogs), pad buttons via padEvent(); Nukora's own keys are refused by a list
  (with the modal settings dialog open, window Shortcuts do not fire, so they
  would otherwise be bound and then lost to the shortcut). Session volume
  scales samples (0-100). SystemInfo::pixel_aspect (NES 8/7) drives the view's
  TV shape (whole pixels vertically, 8/7 as wide). EmulatorView's property is
  `smoothPixels` (QQuickItem already has `smooth`).
- Data folder (M12): `default_data_dir()` (frontend/paths.*): NUKORA_DATA_DIR, else
  %APPDATA%\Nukora / ~/Library/Application Support/Nukora / $XDG_DATA_HOME or
  ~/.local/share/Nukora (= Qt's AppDataLocation with no organization name; the Qt
  shell sets none on purpose). Both programs run Session with `organized`:
  saves/<system id>/, states/<system id>/, screenshots/<system id>/, files named
  after the ROM's stem (renaming a ROM detaches its saves, as in most
  emulators). `import_beside_game` copies <stem>.<ext> and <stem>.state1-9 from
  beside the ROM when the data folder has none (copy, never move). All paths
  are UTF-8 std::strings converted with utf8_path()/utf8_string() (MSVC would
  read a plain std::string path in the ANSI code page: "Jeux vidéo" broke).
  `--data-dir DIR` in both programs. Session::close() ends a game without
  loading another (the Qt shell's "back to the library").
- Library (M12, frontend/qt/library.*, game_list_model.*, LibraryPage.qml):
  SQLite through Qt SQL (QSQLITE ships with Qt; windeployqt copies
  sqldrivers/) in <data>/library.sqlite3, PRAGMA user_version 1. Tables:
  folders(path); files(path, folder ('' = opened directly), size, mtime, hash,
  crc32, system); games(hash, system, added, favorite, hidden, snapshot_time);
  sessions(id, hash, started, seconds). Identity: SHA-1 (+ CRC32 kept for
  game databases later) of the file minus `CoreEntry::header_size` (NES: the
  16-byte iNES header, as No-Intro counts). A file is re-hashed only when its
  size or mtime changed. Scans run on a std::thread and are applied on the GUI
  thread in one transaction; a folder that is missing (unplugged drive) keeps
  its files; removing a folder drops its files but play time stays with the
  hash. Titles are computed from the current file name each time
  (`clean_title`, frontend/game_title.*: (...)/[...] groups -> tags, ", The" ->
  "The ..." for a few languages' articles, underscores -> spaces in one-word
  names). Watch out: a null QString binds as SQL NULL (opened files' folder is
  bound as "" for that reason). The model sorts favorites first in every
  order (name / last played / time played / recently added), filters
  (search in title, tags, system; favorites only; hidden shown on demand) and
  formats "3 h 12 min", "Yesterday"...; snapshot URLs carry ?v=<time> so QML
  reloads a new one. Backend: recordFile() + beginSession() at load; real time
  while running and not paused (a stall counts at most 1 s), written every 30
  s and at the end; snapshot (PNG at the display size) after 2 min of play and
  on leaving after 30 s (Options, shortened in tests). Settings (settings.h):
  QSettings INI in <data>/settings.ini: window size/maximized, integer scaling,
  mute, slot, library sort and filters. The Qt window shows the LibraryPage
  (a Pane, in a Loader) whenever no game runs; game-only shortcuts are
  disabled there; Ctrl+L closes the game.
- Display sync (M11 fix after the user found the Qt shell choppy at "60 fps"):
  with three clocks (the worker's 60.0988 Hz, a GUI poll, the screen's vsync)
  frames landing near a vsync boundary were shown twice or skipped. Now the
  window's frameSwapped (render thread, DirectConnection) ticks the
  EmulationThread: `frames_for_vsync()` gives exactly 1 per refresh when the
  rates are within 0.4% (the audio rate control, up to 0.5%, absorbs the
  0.16% of 60 Hz vs 60.0988), else spreads frames (144 Hz: 60 of every 144
  refreshes get one). It only switches on after 30 presents one refresh apart
  (needs continuous refreshing: the view marks its node dirty every sync and
  the Backend asks for a refresh after every present while a game runs), off
  while paused, and off for good if presents come faster than 0.8 x the
  refresh (no vsync). Never with the software renderer. The EmulationThread
  falls back to its own clock when no tick comes for 1.5 periods (minimized
  window), runs at most 2 queued ticks back to back, and on Windows raises the
  timer resolution to 1 ms (timeBeginPeriod, winmm) for its waits.
- Only `frontend/sdl/` touches SDL2, only `frontend/qt/` touches Qt. Since M11
  the sandbox has real SDL 2.30 and Qt 6.4 (apt), so both programs are built
  and run headless there (SDL dummy drivers, Qt offscreen); `make
  sdl-syntax-check` (against `tools/mock_sdl/SDL.h`) remains for quick checks.
- (All of the following were eyeballed and confirmed by the user.) Things checked on first real run: window opens at 3x, picture is crisp and not
  blurred, keyboard + gamepad work, no tearing/stutter, title shows ~60.1 fps,
  drag-and-drop loads, F5/F8 round trip, F12 writes a .bmp beside the ROM, closing
  the window exits cleanly.

## Audio (M8)
- `Apu` (nes/core/apu.*): pulse x2 (duty sequencer counts down from 0 after a
  $4003 write; envelope; sweep, whose target mutes the channel even while the
  sweep is disabled; pulse 1 negates with ones' complement), triangle (timer at
  CPU rate, linear counter; holds its level when stopped: no click), noise
  (15-bit LFSR, tap 1 or 6), DMC (output unit, memory reader, IRQ, loop, $4011).
  Pulse/noise timers run at half the CPU rate. Frame sequencer: quarter frames
  clock envelopes + linear counter, half frames lengths + sweeps; a 5-step $4017
  write clocks both at once.
- DMC fetch = the DMA unit's job (see Timing model: DMA unit); reload 4 cycles,
  load 3, +2 inside OAM DMA.
- Mixer: the nonlinear formulas as tables (pulse 95.52/(8128/n+100), tnd
  163.67/(24329/n+100), n = 3T + 2N + D). Then the console's analog stages at CPU
  rate: high-pass 90 Hz, high-pass 440 Hz, low-pass 14 kHz (first-order each).
  The triangle idles at level 15, so power_on starts the filters settled on that
  DC level (otherwise every ROM load pops).
- `common/resampler.h` (console-agnostic): box-average into 4 x 48 kHz with
  fractional bin edges, then a 64-tap Blackman-windowed sinc (cutoff 0.45 x
  48 kHz) keeping 1 sample in 4. Measured: 15 kHz passes at -0.1 dB, 37 kHz
  aliases arrive ~80 dB down. Output s16 stereo (mono duplicated), FIFO capped
  at 65536 frames. Not in save states (not machine state).
- Console API: `audio_sample_rate()` (48000), `drain_audio()`,
  `set_audio_rate_scale()`. Platform API: `open_audio/queue_audio/audio_queued/
  clear_audio` (defaults: no sound). SDL: `SDL_QueueAudio`, 512-sample device
  buffer, SDL converts if the device wants another format.
- App: queues each frame's samples; target queue 50 ms; rate scale = 1 + 0.5% x
  (target - queued) / target, clamped; primes 25 ms of silence when the queue
  is empty; drops a queue > 4 x target; silent while paused / fast-forwarding /
  muted (M, --mute). Video pacing stays the master clock.
- Cost: about 11% of emulation time unoptimized, ~14x real time overall at -O2.
- Listening check done in the sandbox: a tune rendered through the real path
  had every spectral peak at the expected note frequency.

## Architecture
- `common/` (library `emu_common`): types, `Archive`, `Resampler`, and the
  Console interface v2 (`console.h`): SystemInfo (id, name, extensions);
  VideoFrame with pitch and a display size (a core that doubles its resolution
  keeps the display size); frame_rate(); audio with rate scale; ports ->
  devices -> inputs, each input naming the Roles that drive it (the frontend's
  virtual controller: D-pad, A B X Y, L R L2 R2 L3 R3, Start, Select, two
  sticks), InputState = one s16 per input; plug()/plugged(); memory_regions()
  (live views; persistent ones are battery saves kept as "<game>.<ext>";
  mapped ones carry the CPU address, for achievements and debuggers);
  options() / set_option() (generic choices, e.g. NES "mmc3_irq"); save_state.
  `core_registry.*`: CoreEntry {info, probe (0 no / 1 extension / 2 signature),
  create}; detect() picks the highest, ties to the first registered.
  `state_file.*`: "NUKORASTAT" header (format 1, system id, unix time, RGB
  thumbnail <= 128x128 from the display size) around a core's payload.
  `patch.*`: CRC32, IPS (incl. RLE, truncation), BPS (all checksums checked).
- `testcore/`: the test console (see testcore.h), registered as "test" /
  ".ntest". It exists so the interface cannot quietly become NES-shaped.
- `nes/core/`: `Cpu` (per-cycle bus accesses; each access = begin/end cycle),
  `Bus` (decode + clock + NMI/IRQ lines + DMA request), `Ppu`, `Apu`,
  `Cartridge`/`Mapper`, `Nes` (Console impl), `trace`.
- Mappers (`nes/core/mappers/`): `Mapper` base has banking helpers that wrap
  modulo the memory size; optional services are opt-in flags: `wants_cpu_cycles`
  (FME-7 counter), `wants_ppu_address` (MMC3 A12). Revision switches live in
  `MapperOptions` (`Nes::mapper_options()`, or the generic option "mmc3_irq";
  take effect at the next load). Files: nrom,
  simple_mappers (2, 3, 7, 11, 28, 34, 66, 78, 180), mmc1, mmc2 (9, 10), mmc3
  (4, 118), fme7 (69; the 5B sound is not emulated).
  Mapper details learned the hard way: MMC1 ignores the second write of a
  read-modify-write (consecutive cycles); mapper 34 is BNROM with CHR RAM and
  NINA-001 with CHR ROM (or submapper); mapper 78 defaults to submapper 3 (Holy
  Diver, H/V mirroring); mapper 28 (Action 53): in the single-screen modes the
  page is mode-register bit 0, and bit 4 of a write to register $00/$01 updates
  that bit (found by experiment against Holy Mapperel); power-on state must make
  the reset vector reachable.
- Battery saves: persistent `memory_regions()`. `Nes` reports "ram" (2 KB,
  $0000) and "prg_ram" ($6000; persistent, ext "sav", when the header's battery
  bit is set). `App` keeps each as `<rom stem>.<ext>` (in `data_dir` if set,
  else beside the ROM), written via a .tmp file + rename only when changed. A
  shorter file fills the start; a larger one is ignored with a message.
- Components raise interrupts via the Bus; the CPU pulls them. Nothing holds a
  CPU pointer. The Ppu owns its framebuffer (heap, 256x240 0x00RRGGBB; not saved
  in states). Save state format version 5 (rom hash checked; 4 = APU channels,
  5 = M9 timing state: DMC due cycle, APU cycle count, controller run state,
  overflow dot, last $2007 read).

## Known gaps / TODOs
- M13 leftovers: no leaderboard UI beyond toasts; no rich presence display;
  achievements' progress indicators are not shown; hardcore needs RA approval;
  no cheat database (codes are typed); box art only (no title screens/snaps
  from libretro); the SDL program has none of the M12/M13 Qt features except
  the data folder, PNG screenshots and cheats-free play.
- M12 leftovers: no grid view; no box art (M13, libretro-thumbnails by
  No-Intro name, needs a DAT for names); no game database (titles come from
  file names); archives (.zip) are not scanned; the list model is reset on
  every change (fine for thousands of games; selection jumps to the top after
  a favorite toggle); folders are rescanned at start-up and on demand, not
  watched; a patched game (.bps beside it) counts as the original game.
- M11 leftovers: no recent-files list, no key/pad remapping UI,
  no gamepad hotkeys; a new texture is created per frame (fine at NES sizes;
  revisit for SNES hi-res). Display sync is verified only by unit tests and
  simulated presents in the sandbox (no GPU/vsync there): the user's screen is
  the real test. The SDL program stays as the fallback and test bed.
- M10 leftovers: no UI for choosing what is plugged into a port (the interface
  has plug(); the SDL frontend always uses device 0); no per-game options file
  (only --set on the command line); threaded mode is opt-in until tried on real
  machines; the NES pixel-aspect (8:7) option still absent.
- Frontend TODO: screenshots as PNG (not JPG: lossy artifacts ruin pixel art; needs a small
  PNG/deflate writer, no zlib dependency), no rewind, no config file, no debugger views, no 8:7 pixel
  aspect option.
- APU: no expansion audio (VRC6, Sunsoft 5B, MMC5, N163), NTSC tables only. Not
  modeled: DMC DMA aborts ($4015 disable timing, the "unexpected reload" of late
  2A03G/H), the aliasing of a $4016 read to $4017/$4015 during DMA. No audio
  while fast-forwarding (by design), no volume control beyond mute.
- License: MPL 2.0. Every .cpp/.h starts with the 5-line `// Copyright (c) 2026
  Nukora ...` notice (CMakeLists.txt, Makefile, .py: same text with `#`). New files
  must get it too; gen_palette.py emits it into palette.h.
- PPU: sprite evaluation is computed in one step (only the overflow flag's
  timing is modeled; a game rewriting OAM mid-evaluation would differ);
  $2004/$2007 behaviour *during rendering*
  (OAM access, v glitches) not modeled; PPUMASK write latency not modeled; the
  ~29658-cycle register warm-up after reset not modeled; NTSC only (no PAL/Dendy).
- Unstable unofficial opcodes (XAA $8B, LXA $AB, SHA/SHX/SHY/TAS) use the
  common emulated behaviour; blargg excludes most of them.
- Save states are host-endian. Power-on CPU RAM is zeroed (real HW is
  unspecified); power-on palette RAM is blargg's console's leftovers
  (power_up_palette), likewise one real possibility among many.
- Boards without RAM logic (mappers 2, 3, 7, 11, 28, 34, 66, 78, 180) get plain
  RAM at $6000-$7FFF whenever the header gives the cartridge any (iNES 1.0:
  always 8 KB), as NROM already did; NES 2.0 "no RAM" stays open bus.
- Mappers outside the list above are a clean "mapper N is not supported yet" error.
  No MMC5, VRC*, Namco 163, expansion audio. MMC3 IRQ revision is a global option,
  not chosen per game (NES 2.0 submapper is not consulted for it).

## Environment (user's machine)
Windows, MSVC/Visual Studio generator (multi-config), project path contains
spaces (OneDrive). Qt 6.12.1 (MSVC 2022 64-bit, online installer) at
`C:\Qt\6.12.1\msvc2022_64`: pass it as `-DCMAKE_PREFIX_PATH`. Consequences: use CMake, not the Makefile (POSIX-only);
ctest needs `-C <config>` (without it ctest prints "Test Passed" with
`Command: NOT_AVAILABLE`: nothing ran); avoid shell-isms in build files; the SDL2
frontend must be set up for Windows (vcpkg or SDL2 dev package via CMake).

## Gotcha: stale builds after extracting a new zip over an old tree
Zip entries carry naive local times (the sandbox is UTC; the user is UTC+1/+2), so
extracted files can look *older* than the user's existing object files. The build
then skips recompiling them and links objects compiled against the old struct
layout (Nes/Bus/Ppu change often): wrong register reads, then SEGFAULT in every
test that constructs a `Nes` and whose own .cpp did not change (seen after the
renderer drop: 55/60 SEGFAULT). Fix: delete `build/` (or `cmake --build build
--clean-first`) after every extract. Zips are now stamped a few hours ahead.
Diagnostic: run `nestest_runner` directly; a stale build usually crashes at once.

## Build / test
    # Windows, the Qt shell:
    #   cmake -B build -DNUKORA_BUILD_QT=ON -DCMAKE_PREFIX_PATH="C:/Qt/6.12.1/msvc2022_64"
    #   cmake --build build --config Release --parallel ;  build\frontend\qt\Release\nukora-qt.exe
    #   (--parallel: projects at once; /MP: files at once (MSVC + VS generator). NUKORA_BUILD_TESTS=OFF: no tests.)
    #   (building only --target nukora_qt leaves qt_shell_test unbuilt: ctest says "Not Run")
    # Windows / any generator (primary). To also build the SDL program:
    #   cmake -B build -DNUKORA_BUILD_FRONTEND=ON   (downloads+builds SDL2 unless it is installed)
    #   cmake --build build --config Release --target nukora ;  build\Release\nukora.exe game.nes
    # Windows / any generator, tests only:
    cmake -B build
    cmake --build build --config Debug
    ctest --test-dir build -C Debug --output-on-failure
    cmake -B build -DEMU_SANITIZE=ON        # GCC/Clang only
    # POSIX sandbox: make test   (or pip-install cmake and use the commands above)
    # Mutation testing: a throwaway script applied exact-text mutations, rebuilt,
    # and ran the unit tests (not kept in the repo; the mutation list is described
    # under Tests).

## Achievement badges as local files (post-M13 fix)
The previous round gave each QML network manager its own QNetworkDiskCache on one
shared folder (not safe: Qt image loading uses several managers on several threads),
so badges sometimes went missing. Now Nukora saves badges itself: `Library::storeAchievements`
asks (`badgesWanted`) for any badge not in `<data>/badges/`, `Metadata::fetchBadges`
downloads them (`.part` then rename), and `Library::localBadge` maps a badge URL to its
file for the library rows, both Achievements lists and the unlock card. The cache
factory (`network_cache.h`) is gone; `<data>/cache/network` can be deleted.
Root cause of the missing achievements, found after: `Achievements::stopGame`/`startGame`
unloaded the rc_client game and emitted `progressChanged` while `gameActive()` was still
true, so Backend's keep-the-list handler stored an empty list over the game's list on
every close or game switch ("0 of 0" in the library). Now the game stops reading as
active before its list is unloaded, and Backend never stores an empty list.

## SNES plan (agreed with the user after v0.4.0-alpha)
Decisions: PPU = scanline renderer with catch-up (render the line up to the
current dot before a mid-line register write); the SPC700 IPL ROM embedded,
coprocessor firmware (DSP-n, Cx4, ST01x) supplied by the user like games;
PAL (50 Hz) from M15; controller drawings as above.
Architecture: master-clock scheduler (21.477 MHz NTSC), the CPU drives and
the PPU catches up; the APU on its own 24.576 MHz clock at the real ratio,
caught up on every $2140-$2143 access and at least once a scanline. Console
interface v3: frame size can change per frame (256/512 wide, 224/239/448/478
high). Cheats/patches: 24-bit addresses (PAR, SNES Game Genie). Input: 12
buttons (roles X, Y, L, R already exist). RA console 3 (WRAM + SRAM mapped).
A speed benchmark from M15 on.
Milestones: M14 65C816 (SingleStepTests) · M15 5A22 system (map, LoROM/HiROM/
ExHiROM, SRAM, scheduler, NMI/IRQ/timers, mul/div, DMA/HDMA, auto-joypad,
PAL) · M16 SPC700 + IPL + timers + port sync · M17 S-DSP (+ .spc player) ·
M18 PPU 1 (modes 0-6, sprites, windows, colour math) + frontend: first games
· M19 PPU 2 (Mode 7, hi-res, interlace, mosaic, offset-per-tile, mid-line) +
compatibility · M20+ coprocessors (SuperFX, SA-1, DSP-n, S-DD1, Cx4, SPC7110,
ST01x, OBC1). Test ROMs: SingleStepTests 65816/spc700, gilyon snes-tests,
PeterLemon, undisbeliever (GitHub, reachable from the sandbox); blargg SPC
tests from the user.
Re-planned in M18: Mode 7, hires, interlace, mosaic, offset-per-tile and the
mid-line catch-up all landed in M18, so M19 is compatibility: commercial games
on the user's machine, the PPU's finer timing (see M18's "not modelled"), the
SNES Game Genie, speed.

## SNES compatibility (M19)
- The user played A Link to the Past (to the first heart container) and Super
  Mario World: no issues (the Lamp achievement was the set's own rule).
- While the PPU draws, it owns the address lines of CGRAM and OAM:
  - CGRAM ($2122 writes, $213B reads) on visible lines with the display on,
    H 88-1095: the index of the last pixel drawn (Ppu::cg_beam_, kept by
    compose(); per layer, Line::bg_cg holds each pixel's index; direct colour
    counts as 0). The CPU's own address still advances.
  - OAM ($2104 writes, $2138 reads) with the display on and V < vdisp (line 0
    too: it evaluates line 1): dots 0-255 the sprite under evaluation
    ((first + dot/2) * 4), later the high table ($200 + (dot-256)/2). Games
    write OAM in vblank; the test harness now forces blank around its own
    OAM writes, as it already did for VRAM.
- Sprites are evaluated on the line before: after INIDISP ends a forced
  blank on line v-1 at H >= 88 (or on line v itself), line v has none.
- Not done (no game seen needing them; NOTES M18 "not modelled" otherwise
  stands): the PPU's fetch pipeline within a line, VRAM reads during display,
  the INIDISP/SETINI early-read glitches and the 5A22 v1 DMA/HDMA crash
  (undisbeliever's hardware-glitch-tests, chip-revision specific), the
  1-chip brightness delay (an analog effect).
- Tests: snes_ppu_test's three new blocks (CGRAM write mid-line lands on the
  drawn index, OAM write mid-line lands at the evaluated sprite (byte 404 at
  HTIME 128), sprites after display-on at line 100: none on 100 and 101, back
  on 102). Every CRC check unchanged.

## DSP-1 to DSP-4 (M21: snes/core/upd7725.*)
- One core for the four: the NEC uPD7725 runs the chip's own firmware (LLE),
  supplied by the player: <data>/firmware/dsp1b.rom (or dsp1.rom), dsp2.rom,
  dsp3.rom, dsp4.rom; 8 KiB each: 2048 24-bit program words then 1024 16-bit
  data words, little-endian. The Qt shell creates the folder at start; a game
  without its firmware is refused with the file name and the folder
  (Console::set_firmware_dir, set by Session before load; beside the game
  without a data folder). Which DSP: header chipset $03-$05 (high nibble 0),
  then the title (DUNGEON MASTER: 2, SD...GX: 3, TOP GEAR 3000 / TG3000: 4,
  else 1).
- Instructions: OP/RT (ALU on A or B with P from RAM/IDB/M/N; a move from 16
  sources to 16 destinations; DP low inc/dec/clear and high XOR; RP
  decrement; RT returns), JP (the flag/DP/RQM conditions, JMP, CALL), LD
  (16-bit immediate to a destination). M,N = K x L after every instruction
  (M = product >> 15, N = product << 1). Carry in from the other
  accumulator's flags; OV1/S1 as Mesen2/bsnes. 7.6 MHz, one instruction a
  cycle, run_until(master clock x 7.6 MHz / the master's frequency).
- The SNES side: SR (high byte; RQM bit 7) and DR (16 bits as two bytes with
  DRS, or 8 with DRC). Reading DR in the chip (move source 8) or writing it
  (destination 6) raises RQM. Maps (bank, address, SR bit): LoROM up to 1 MiB
  $20-$3F:$8000-$FFFF (A14); LoROM 2 MiB $60-$6F:$0000-$7FFF (A14); HiROM
  $00-$1F:$6000-$7FFF (A12); DSP-4 $30-$3F:$8000-$FFFF (A14); with the $80
  mirrors. Synced on every access and at line ends.
- A game's polling loop gives the chip a few instructions between seeing RQM
  and touching DR. The test harness waits ~40 master clocks per poll: polling
  every few clocks catches the firmware between raising RQM (on reading the
  command) and switching DR to 16 bits, which no real CPU loop is fast enough
  to do.
- Tests: snes_dsp1_test (needs dsp1b.rom in snes/tests/firmware/, git-ignored,
  not zipped; NUKORA_SNES_FIRMWARE elsewhere): command $00 multiply (5 cases
  against (a x b) >> 15), $04 triangle at 0/45/90/180 degrees (45: $2D41,
  $2D41), $08 radius of (300, 400, 1200) = 2 x 1690000 (the firmware's fixed
  point; snes9x's HLE doubles it too), the 2 MiB LoROM and HiROM maps, a
  missing or wrong-sized firmware, the console finding the file (and naming
  the folder when it cannot), a save state between parameters. ASan/UBSan
  clean. DSP-2/3/4 run the same core but are untested (no firmware here).

## ST010/ST011 (M27: the uPD96050, in snes/core/upd7725.*)
- F1 ROC II (ST010, 11 MHz) and Hayazashi Nidan Morita Shougi (ST011,
  15 MHz). Header chipset $Fx with $FFBF = $01; told apart by title ("MORIT"
  or "SHOUGI": ST011). Firmware st010.rom / st011.rom: 16384 24-bit program
  words then 2048 16-bit data words, little-endian (53248 bytes).
- The same class as the uPD7725, sized by the firmware type: PC 14 bits,
  RP 11, DP 11, data ROM 2048 words, data RAM 2048 words, 16-level stack.
  Jumps: 11-bit address, 2 bank bits (11-12), and bit 13 from the current
  PC; LJMP/LCALL ($100/$140) clear bit 13, HJMP/HCALL ($101/$141) set it;
  JMPSO ($000); JNSIAK/JNSOAK always taken (no serial device), as bsnes.
  DPL changes clear DP bits 8-10, as bsnes has it. The uPD7725's behaviour
  (and its save-state layout) is unchanged; the DSP-1 tests still pass.
- Boards: DR/SR at $60-$67(/$E0-$E7):0000-3FFF, SR at odd addresses; the
  data RAM at $68-$6F(/$E8-$EF):0000-7FFF, bytes of little-endian words,
  mirrored every 4 KiB. It is battery-backed: a persistent region "dsp_ram"
  (the .srm when the cartridge has no RAM of its own, else .dsp), kept
  through a reset.
- Protocol seen in the ST010 firmware: it puts TR in DR and waits (JRQM)
  for the SNES to take it; then it reads word $10 (command at $20, go flag
  bit 7 of $21), runs the command and clears the flag. Command $06 (signed
  16x16 multiply) answers the product shifted left once (the multiplier's
  M:N), as bsnes' low-level emulation gives it.
- Tests: snes_st01x_test (a uPD96050 program of its own: HJMP with bank
  bits, LJMP, HCALL/RT, RAM past 256 words, SNES access and mirrors, DR
  handshake, RAM kept through reset, the firmware named when missing; with
  the firmware: ST010 command $06, ST011 settling into its wait loop).

## CX4 (M26: snes/core/cx4.*)
- Mega Man X2/X3. Header chipset $F3 with $FFBF = $10. Firmware: cx4.rom
  (1024 24-bit words, little-endian: the data ROM; reciprocals, sines...;
  sha1 a002f4ef...) from the firmware folder, given through
  Snes::set_dsp_firmware; refused without it, naming the file.
- The HG51B169 as bsnes' HG51B (byuu), checked line by line against its
  source: 24-bit A, 48-bit multiplier, MDR/MAR bus port (registers $2E/$2F
  start a cartridge read/write with the ROM/RAM wait count; WAIT), ROM/RAM
  buffers, DPR, 16 GPRs ($60-$6F, mirrored $70-$7F), constants $50-$5F
  (the game's own table at ROM $32316 agrees), P (15-bit page), 8-deep call
  stack. Programs come from the cartridge (cache base + bank*512) into two
  256-word cache pages (lockable; $7F48 force-loads one); running off a
  page's end continues into page 1 at P, else halts.
- Opcodes by high byte: $00-$07 NOP; $08-$1B JMP (always/Z/C/N/V; bit 9
  far); $1C-$1F WAIT; $20-$23 NOP; $24-$27 SKIP V/C/Z/N (bit 0 = the flag
  value that skips); $28-$3B JSR (same conditions); $3C-$3F RTS; $40-$43 INC
  MAR; $48-$4F CMPR (reg/imm - A<<s); $50-$57 CMP (A<<s - reg/imm); $59 SXB,
  $5A SXW; $60-$63 LD A/MDR/MAR, reg and LD P, gpr; $64-$67 the same with
  imm; $68-$6A RDRAM byte, A; $6C-$6E RDRAM byte, DPR+imm (addresses >= $C00
  fold down by $400); $70-$73 RDROM A; $74-$77 RDROM imm; $7C/$7D LD PL/PH;
  $80-$9F ADD, SUBR, SUB (shift 0/1/8/16 in bits 8-9), MUL (signed 24x24;
  imm unsigned); $A0-$BF XNOR, XOR, AND, OR; $C0-$DF SHR, ASR, ROR, SHL
  (count > 24: 0); $E0/$E1 ST reg, A/MDR; $E8-$EE WRRAM; $F0-$F3 SWAP;
  $F8-$FB CLEAR; $FC-$FF HALT (X2's routines end with $FC00). Flags and
  the V of SUB as bsnes.
- SNES side, $00-$3F/$80-$BF:$6000-$7FFF: $x000-$xBFF the data RAM (so at
  $6000 and $7000), $xC00-$xFFF the I/O (so at $6C00 and $7C00): $7F40-$7F5F
  (DMA source/length/target, writing $7F47 starts it; cache page (writing
  $7F48 while halted loads it), base, locks; start bank and pc (writing $7F4F
  while halted starts the chip); wait states; $7F51 IRQ disable (1 also
  clears the IRQ line); ROM count; $7F53 halt; $7F55-$7F5C suspend, $7F5D
  resume; $7F5E clears the IRQ flag but not the line; reads of $7F53-$7F5F
  but $7F58/$7F5A: suspended | IRQ << 1 | running << 6 | busy << 7), $7F60-
  $7F7F vectors, $7F80-$7FAF/$7FC0-$7FEF the GPRs byte by byte. HALT sets
  the IRQ flag and the cartridge IRQ line unless disabled.
- While the chip has the bus (cache load, DMA, bus port), the SNES reads
  open bus from the ROM, except $00/$80:FFC0-FFFF, which read $7F40-$7F7F
  (the vectors it gives the SNES); the games wait in WRAM.
- Time: 20 MHz, converted to master clocks (NTSC rate); one clock an
  instruction, branches +2, cache (per byte)/DMA/bus with their waits. Runs
  behind the CPU, synced on $6000-$7FFF, on ROM reads and at each line's end.
- Tests: snes_cx4_test (its own program: every kind of instruction above,
  two pages, the bus port, HALT/IRQ, DMA, ROM blocking and vectors, mirrors,
  status, states; the test board waits in WRAM); snes_game_mega_man_x2 (the
  title's wireframe at frame 4700, when ROM and firmware are present).

## OBC-1 (M25: snes/core/obc1.*)
- Metal Combat: Falcon's Revenge. Header chipset $2x. 8 KiB of battery RAM
  (at least: a smaller header size is raised) at $00-$3F/$80-$BF:$6000-$7FFF;
  everything there is RAM, the registers included, except the ports:
  $1FF0-$1FF3 the selected sprite's 4 bytes (table + 4n), $1FF4 its 2 high
  bits (table + $200 + n/4, bits 2*(n%4); a write changes only that pair).
  $1FF5 bit 0: table at $1800 (else $1C00); $1FF6: sprite 0-127. At power-on
  the settings come from the RAM's $1FF5/$1FF6, read at the first access
  (the frontend copies the .srm in after power-on). As bsnes.
- Tests: snes_obc1_test.

## SPC7110 (M24: snes/core/spc7110.*)
- Header: $FFD6 = $F5 (or $F9 with the RTC), $FFBF = $00; map mode $3A
  ($2A after the speed bit) scores as HiROM; a >4 MiB ROM so marked is not
  ExHiROM (Far East of Eden Zero: 5 MiB).
- Maps: the first 1 MiB is the program ROM ($C0-$CF; $00-$0F/$80-$8F:8000+,
  HiROM style). The rest is the data ROM: $D0-$DF/$E0-$EF/$F0-$FF (and
  $10-$3F/$90-$BF:8000+) show the 1 MiB pages $4831/$4832/$4833 pick. $4834
  bits 0-1: the data ROM's size (1/2/4/8 MiB): addresses mirror within it,
  and below 8 MiB bit 22 reads 0 (as bsnes). Battery RAM (8 KiB) at
  $00-$3F/$80-$BF:$6000-$7FFF only while $4830 bit 7. $50:xxxx reads $4800.
- Decompression ($4801-$480C): $4804 looks up table entry (mode, 24-bit
  address) at $4801-$4803 + 4*index; writing $4806 starts it (instant here;
  $480C bit 7 = ready), skipping $4805/$4806 rows first when $480B bit 1;
  $4800 reads out tiles (8, 16 or 32 bytes for modes 0, 1, 2), decoding a row
  per tile row ($4807 rows per row when $480B bit 0); $4809/$480A count
  down. The decoder is bsnes's (byuu's rewrite after neviksti): binary
  arithmetic coding with 53 model states, contexts from the pixels left,
  above, above-left, a move-to-front colour list, then bitplanes.
- Data port ($4810-$481A): as bsnes (pointer $4811-$4813, offset $4814-$4815,
  step $4816-$4817, mode $4818: step/offset use, signedness, which of $4814 /
  $4815 / $481A adds the offset).
- Arithmetic ($4820-$482F): 16x16 multiply and 32/16 divide (quotient
  $4828-$482B, remainder $482C-$482D; by zero: 0 and the dividend), signed
  with $482E bit 0; instant.
- RTC-4513 ($4840-$4842; FEoEZ): snes/core/epson_rtc.* (its own class since
  the M24 follow-ups). Chip select, then command 3 (read) or $C (write), a
  start register, then nibbles with auto-increment; always ready. The 16
  registers keep their digits exactly as written (as bsnes: a game may
  write patterns and read them back; the first version converted to binary
  and clamped, which a read-back test would fail) and count in BCD by
  bsnes' rules (24-hour, and 12-hour with 12 -> 1 and AM/PM at 11 -> 12;
  months by their BCD index; leap years in BCD). Hold defers a second to
  its release; pause/stop stop counting. Seconds count emulated time; the
  core never reads the host clock: SnesConsole gives the host's local time
  at load (a new clock: that time, battery fine).
- The battery: a persistent 64-byte region "rtc" (the .rtc file): "NRTC",
  version 2, every register field, and the host time it was written (time
  given at load + emulated seconds since). Written after each game write
  (and while stopped); the frontend copies a saved one in after load and the
  chip applies it at its next use, counting on the time that went by while
  Nukora was closed (days, then seconds), as bsnes does.
- M24 follow-ups (the user's Tengai Makyou Zero): "SPC7110 CHECK PROGRAM ...
  RTC BACKUP NG, S-RAM BACKUP OK ... power cycle" on every launch, and no
  .srm. (1) SnesConsole's battery rule knew header kinds 2/5/6, not 9/A
  (coprocessor + RAM + battery + RTC: $F9): the RAM was not saved. Fixed,
  checked in snes_console_test. (2) The clock rewritten as above. (3) The
  real cause, found with the user's ROM and a trace of $4840-$4842: the
  commands were swapped. The game sends 3 then a register then data
  (writes), and $C to read. With them swapped the game's writes went
  nowhere and its reads saw nothing, the check program failed, and as
  nothing in the RAM or clock changed, no .srm/.rtc was written either.
- First start of FEoEZ (as on hardware with a new battery): "backup broken,
  press A" -> SPC7110 CHECK PROGRAM mode 1 (all OK) -> power cycle ->
  "backup broken, press B" -> mode 2 (RTC/S-RAM backup OK) -> power cycle ->
  the game; it then asks for the date and time. snes_power_cycle_check
  (snes/tests) plays this with the .srm/.rtc carried over between boots.
  Gap: the periodic IRQ outputs are not emulated.
- Tests: snes_spc7110_test. Not compared with real data yet: the cross-check
  against snes9x's spc7110dec (the 2008 decoder by byuu and neviksti,
  structured differently: a better oracle than bsnes's own code) is written
  but needs the user's OK to compile downloaded code.

## S-DD1 (M23: snes/core/sdd1.*)
- Maps: $00-$3F/$80-$BF:$8000+ the first 2 MiB, LoROM ($4805 bit 7 folds
  $20-$3F onto $00-$1F, $4807 bit 7 $A0-$BF); $C0-$FF four 1 MiB windows
  (C0-CF, D0-DF, E0-EF, F0-FF) through $4804-$4807 (low nibble; stored &
  $8F); battery RAM LoROM style ($70-$7D). Registers $4800/$4801 (channels:
  both bits set = decompress), $4804-$4807, readable.
- The S-DD1 sees the CPU's writes to $43x2-$43x6 (source address, byte
  count). A read at an enabled channel's source address (DMA in fixed-address
  mode; the CPU's own reads count too, as bsnes) starts the decompressor at
  the first and returns its bytes; after `count` bytes the channel's $4801
  bit clears. Other reads: ROM through the windows.
- Decompressor (as bsnes/snes9x, after Andreas Naive): input manager (the
  first byte's high nibble is the header: bitplane layout and context bits),
  eight Golomb bit generators (order n: code word "0" = 2^n MPS, "1"+n bits =
  a run of reversed-complement MPS then one LPS), probability estimator (32
  contexts, 33-state evolution table; the MPS flips on an LPS in states 0-1),
  context model (2/4/8 bitplanes or 8-bit pixels; 4 context-bit layouts),
  output as tile byte pairs or pixel bytes.
- Header: map mode $22/$32 scores as LoROM; a >4 MiB ROM whose LoROM header
  says S-DD1 is not taken for ExHiROM (Star Ocean: 6 MiB).
- Tests: snes_sdd1_test (maps and folds, registers, decompression through a
  real DMA, a second channel copies ROM, channel release, an all-zero stream,
  the first bits of an all-ones stream worked by hand, four header layouts
  split by a save state). Cross-checked (sandbox only, with the user's
  approval; not part of Nukora) against snes9x's sdd1emu.cpp, an independent
  implementation: 4000 random streams of four densities, all 16 headers,
  4.2 M bytes: identical. Star Ocean runs well (the user).

## SA-1 (M22: snes/core/sa1.*)
- A second W65816 (the same class as the 5A22's CPU) with its own Bus: the
  Sa1 class. 10.74 MHz: ROM, I-RAM, registers and internal cycles cost 2
  master clocks, BW-RAM 4. The waits when both CPUs want ROM or BW-RAM in the
  same cycle are not modelled (bsnes does); nor is the arithmetic unit's
  delay (results are there at once).
- Sync: behind the SNES CPU, caught up (run_until) when the SNES touches its
  registers ($2200-$23FF), I-RAM ($3000-$37FF), BW-RAM ($6000-$7FFF, $40-$4F)
  or the bank-0 vectors ($FFE0+, which SCNT can replace), and at every line's
  end. ROM reads need no sync. The IRQ to the SNES is updated at each sync,
  so it can be up to a line late when the SNES is not touching the cartridge.
- Maps. SNES: I-RAM $3000-$37FF, BW-RAM block (BMAPS) at $6000-$7FFF and
  linear at $40-$4F, ROM through the Super MMC ($00-$3F/$80-$BF:8000+ in four
  1 MiB windows C/D/E/F, each its own MiB unless its register's bit 7
  projects the register's choice there; $C0-$FF always by the registers).
  SA-1: I-RAM also at $0000-$07FF, BW-RAM block (BMAP; bit 7: the bitmap
  view) at $6000, $40-$4F linear, $60-$6F the bitmap (one pixel per address,
  4 bpp low nibble first or 2 bpp low bits first: BBF). Its vectors come from
  CRV/CNV/CIV ($00:FFFC/FFEA/FFEE); the SNES's NMI/IRQ from SNV/SIV when SCNT
  says so.
- CCNT: the SA-1 starts at CRV when RESB goes from 1 to 0 (held in reset at
  power-on), waits while RDYB, gets an IRQ (flag; line if CIE) or an NMI
  (edge, if CIE). SCNT raises the SNES's IRQ (with SIE). Messages both ways.
- Arithmetic as bsnes: signed 16x16 (32 bits), signed / unsigned division
  (remainder always positive), multiply-accumulate in 40 bits with overflow;
  MB cleared after each, MA too after a division; setting ACM clears MR.
- Variable-length bits: VDA+VBD as bsnes (fixed mode steps on VBD writes,
  auto mode on reads of $230D); reads 24 bits from ROM/I-RAM/BW-RAM.
- DMA: ROM/BW-RAM/I-RAM to I-RAM (starts on DDA's middle byte) or BW-RAM (on
  the high byte), not to itself; BW-RAM addresses as 18-bit offsets. Type 1
  character conversion: DDA's middle byte raises the SNES's character-DMA
  flag; the SNES's reads of BW-RAM then return converted tiles (each tile
  converted into I-RAM at DDA on its first byte) until CDMA bit 7. Type 2:
  every 8 pixels written to BRF become a tile row in I-RAM (bsnes' layout).
- Timer: H/V (1364 clocks a line, 262/312 lines) or linear (18 bits); IRQ on
  H, V (at H=0) or both; CTR resets it; HCR/VCR latched on reading $2302.
- Write protection: I-RAM's (SIWP/CIWP, per 256 bytes) applied; BW-RAM's
  (SBWE/CBWE/BWPA) not, as bsnes.
- Header: map mode $23 scores as LoROM; chipset $3x; BW-RAM size from $FFD8
  (the .srm).
- Speed: both CPUs busy with the SNES polling I-RAM: ~350 fps in the sandbox
  (-O2).
- Tests: snes_sa1_test (an SA-1 program in ROM: start from reset, I-RAM both
  sides, the three arithmetic modes, variable-length bits, bitmap 4/2 bpp and
  BMAP, BW-RAM windows, DMA, type 2 then type 1 conversion, IRQs both ways,
  the timer, I-RAM protection, the Super MMC incl. projection, vector
  replacement, save states). Not checked against real hardware: no SA-1 test
  ROMs or games in the sandbox; games are the real test.

## Super FX (M20: snes/core/gsu.*)
- Order changed from the plan (DSP-1 first): the Super FX needs no firmware
  and PeterLemon's CHIP/GSU tests exist, so it could be verified here.
- Core: 16 registers, SFR (Z CY S OV G R ALT1 ALT2 IL IH B IRQ), prefixes
  (ALT1-3, TO/WITH/FROM; MOVE/MOVES with B), every opcode of fullsnes' table.
  R15 is the address of the byte in the one-byte pipeline: pipe() returns the
  pipeline and loads the next byte; writing R15 (any instruction, the SNES)
  makes the next load come from R15 without advancing, so the byte after a
  jump/branch/LOOP (the delay slot) runs first. Branch target = address of
  the delay slot + offset; LINK #n = R15 (the next byte) + n. STOP: G off, the
  IRQ flag on (the line to the CPU unless CFGR bit 7), pipeline NOP, R15 at
  the byte after STOP. Branches do not end a prefix sequence (as bsnes).
- MERGE's Z flag is set when (R & $F0F0) != 0 (PeterLemon's hardware
  results; the "== 0" in some descriptions fails his test).
- Memory: GSU banks $00-$3F 32 KiB ROM (both halves), $40-$5F 64 KiB ROM,
  $70-$71 RAM (words: high byte at addr^1). Game pak RAM sized by header
  $FFBD (Cartridge; at least 32 KiB). The SNES side (Snes::gsu_read/write):
  $3000-$34FF registers and cache, $6000-$7FFF the RAM's first 8 KiB,
  $00-$3F:8000 LoROM, $40-$5F linear, $70-$71 RAM. With GO and RON the CPU's
  ROM reads give the vector pattern (00 01 00 01 04 01 00 01 00 01 08 01 00 01
  0C 01: vectors into WRAM $0100-$010C); with GO and RAN, RAM is open bus.
  The GSU waits (instruction boundary) for ROM/RAM the SNES has taken back.
- Cache: 512 bytes, 32 lines of 16, from CBR (CACHE: R15 & $FFF0, flushed
  when it changes; LJMP and PBR writes flush; the SNES stopping it resets CBR
  to 0); a line loads whole on a miss. The SNES's $3100+i is the cache's byte
  i; writing a line's last byte marks it valid (CACHEINJECT passes).
- Timing (bsnes' measurements, master clocks): cache hit 1 (21 MHz) / 2
  (10.7 MHz); ROM, RAM and a cache line's bytes 5 / 6; the ROM buffer ready
  5 / 6 after R14 changes (GETx/ROMB wait); FMULT/LMULT 3x or 7x the cycle
  (CFGR bit 5); MULT one cycle more unless fast. PLOT writes pixels straight
  to RAM; its pixel cache is modelled for time only (a flush of bpp bytes when
  a new 8-pixel group starts).
- Runs behind the CPU: Snes::sync_gsu() (run_until the CPU's clock, then the
  IRQ line) on GSU register/RAM accesses, on ROM reads while GO, and at every
  line end; Cpu::set_cart_irq() ORs the GSU's line with TIMEUP.
- PLOT layouts: 128/160/192 lines high (column-major tiles) and OBJ mode;
  2/4/8 bpp; transparency (POR 0), dither (POR 1), high nibble / freeze high
  (POR 2/3) for COLOR/GETC. RPIX reads back. Snes::gsu() for tests.
- Tests: snes_gsu_<name> x 31 (PeterLemon's instruction tests, PASS/FAIL
  read off the screen), snes_gsu_GSU<bpp>256x<h><demo> x 27 (CRC; pixel-
  identical to his screenshots except 256x192 PlotPixel, whose screenshot is 2
  lines higher than its own HDMA table puts it, while the 128- and 160-line
  versions, same code, match exactly), snes_gsu_test (delay slot, LOOP,
  LINK/JMP, ROM buffer + ROMB + GETBH/GETBS, cache timing and the $3100
  window, 10.7 vs 21 MHz, PLOT/RPIX/transparency/OBJ layout, LJMP into RAM,
  the IRQ line, the CPU's view while GO, stopping from outside, save states
  mid-run), snes_console_test (a Super FX cart loads with its RAM as .srm).
  ASan/UBSan clean.
- Not done: the GSU's exact pixel cache (RPIX after PLOT ordering is the
  same; only timing could differ), RAN/RON waits mid-instruction, the MARIO
  chip's / GSU-1's differences (VCR reads 4), Doom's and Yoshi's 128 KiB
  extended RAM quirks.

## Diagnostics (after M18)
- <data>/nukora.log (previous run: nukora.old.log; capped at 8 MiB):
  everything qInfo/qWarning, rcheevos at INFO (triggers, server calls), the
  state of every achievement when a game loads (active / unlocked /
  DISABLED), RetroAchievements' memory map for the game, "slow step" lines
  when an emulation step takes >= 100 ms (emulation / per-frame hooks /
  cheats+audio / picture hand-off), "interface thread blocked" when the GUI
  thread's 50 ms timer fires >= 300 ms late.
- Battery saves go to disk on Session::FileWriter's thread (newest data per
  file wins; waited for before a game changes, on close and exit, and in
  unthreaded runs). A write stalled by antivirus or a synced folder can no
  longer freeze the game. (A suspect for both the Zelda and ALttP freezes:
  both games write battery RAM on item/progress events.)

## The interface (M35)

- **Tokens and controls:** frontend/qt/style is a Qt Quick Controls style of our
  own ("NukoraStyle", chosen in ui_setup.cpp; anything missing falls back to
  Qt's Basic). Theme.qml holds every colour, size, radius and duration (the
  user's palette; Inter and Manrope; 12/10/8 px; 140/180/200 ms): nothing else
  hard-codes them. Two in-between surfaces, a hover and a danger colour are ours.
  A property may not be called on<Capital>...: QML takes it for a signal handler.
- **Pages** (Main.qml `page`): "home" (HomePage.qml, the carousel), "library"
  (LibraryPage.qml + GameDetails.qml), "screenshots". Home and screenshots are
  unloaded when not shown and while a game runs; the library stays, hidden.
  Consoles.qml lists the consoles, those in development with ready: false. A new
  console needs its entry there and, when there is one, a picture (`art`;
  without one its initials are drawn).
- **GameListModel** has one `collection` ("", "favorites", "recent" or a console)
  and a `filter` inside it; `counts` feeds the sidebar and the carousel.
- **Covers:** the grid's shape follows the console's usual box; images are
  decoded at about the size shown.
- **Without a mouse:** UiNavigator (ui_navigator.*) gives arrow keys that nothing
  used to the nearest control in that direction; Backend sends gamepads there
  (uiPad) while `uiMode` is on, which is whenever the game's picture lacks the
  focus. Arrow keys are offered item by item, not to the window: a popup accepts
  every key. ItemDelegates have no focus policy of their own in Qt: the style gives
  them one. GridView's own Left wraps to the row above: LibraryPage.jump().
- **The game menu** (GameMenu.qml): Esc, the guide button, or both sticks. It
  pauses; a dialog opened from it keeps the pause (`resumeLater`). **Esc no longer
  leaves fullscreen in a game** (F11 or the menu does).
- **A click opens a game's page at once**; a second click within 350 ms plays it
  (an area over the page takes it), so a single click never waits.
- **Drop-downs and Return:** QQuickComboBox chooses and closes on Return's *release*; the
  style opens on the release too (style/ComboBox.qml), or a gamepad's press would open
  and close it at once.
- **OptionList.qml** (cheats, mods) keeps the keyboard's or gamepad's place when its list
  is replaced after each change. A dialog opened while another one closes loses the
  focus to the page: refocus() hands it back.
- **The sidebar's pictures** are the user's console photos, small (the consoles without
  their controllers, 96 px, the Nintendo 64 lightened). Nintendo's logos are not used,
  altered ones neither: a changed word leaves the design recognisable.
- **Hover colours:** a control on a bar must get lighter than the bar (elevatedHover on
  elevated), and fade from Theme.clear(colour), never from "transparent" (black): the
  user saw the bar's buttons flash dark and go back. qt_shell_test samples the pixels.
- **Focus after a menu:** a menu's `closed` comes after the entry it triggered: refocus()
  must do nothing while a dialog is open (activePopups), or the page behind gets
  the keys and the gamepad.
- **The mouse pointer (PointerRefresh):** with G-SYNC/FreeSync on for windows, the screen
  refreshes when the front window presents, so over a still page the pointer
  stutters (known for Blender, Shotcut and Qt itself, QTBUG-90406). The window presents
  at every refresh while the mouse moves over it, and 0.5 s more. The user:
  "the mouse pointer is smooth now".
- **Console pictures (art/consoles):** the user's six photos (Evan-Amos, public domain),
  cropped, 720 px on the long side, Nintendo's logos painted over in the shade and grain
  around them; "Game Boy", "Color" and "Advance" stay.
- **The user's exact Qt here:** a program built with the sandbox's Qt 6.4 runs on
  PySide6's Qt 6.12.1 (LD_LIBRARY_PATH, QT_PLUGIN_PATH and QML_IMPORT_PATH into the
  PySide6 package): qt_shell_test passes there too.
- Snapshots are written with QSaveFile: a page could read one half-written.
- Qt 6.4 is still the oldest version: AbstractButton.click() came later (use
  clicked()). PySide6 on pip is a way to try the QML on the user's Qt.

## Super Game Boy (M36)

- **What it is:** the Game Boy core as Model::Sgb / Sgb2, with gb/core/sgb.* doing the
  work of the SNES program in the cartridge (high level), so no file is needed.
  Off by default (option super_game_boy; super_dual for Color games that support
  both). Only for cartridges whose header asks for it ($0146 = 3, $014B = $33): the
  real one ignores the others' packets too, and what it gives them (built-in palettes
  and borders) is Nintendo's program.
- **Transfers through the screen** are read at the third finished frame after the
  command (the hardware takes five), from the shades after BGP; not counted while the LCD is off.
- **The border** is kept until PCT_TRN completes it, then fades out and in (32 frames
  each: an estimate). Colour 0 of all palettes is one colour, and the border's backdrop.
- **MLT_REQ:** the next player is (player + 1) & the request's value, when P15 rises. The
  useless value 2 needs one more step on the way in (SameSuite command_mlt_req).
- **The divider at the start** depends on the cartridge: the boot ROM sends the header, and
  a 1 bit is one M-cycle shorter than a 0. boot_div-S and boot_div2-S each allow exactly one value, and
  $DCDC - 4 x (ones in the 6 packets) gives both.
- **Clock:** the first model divides the SNES's by 5 (61.17 frames a second, the sound higher
  too); the second has a crystal. Shown with the TV pixel shape 8:7; no LCD ghosting.
- States belong to the machine they were made on (as with colourised games). A
  recording that does not know an option replays with that option's default.

### The real one (icd2.*, super_game_boy.*)
- With the player's dumps in the firmware folder (sgb1.rom + sgb_boot.bin; sgb2.rom +
  sgb2_boot.bin; other usual names too, GbConsole::program_names) the program runs on the SNES core.
  Option super_program: 0 Nukora's own, 1 the program if its files are there (the program's
  default), 2 only that. A running game reports what it really uses (0 or 2), so a recording made with
  the program refuses to replay without it instead of going wrong. super_all: every Game Boy game.
- **The pieces:** snes/core/cart_device.h is a cartridge's outside hardware ($6000-$7FFF);
  SuperGameBoy is one, owning the Snes and the Icd2 and driving the GbConsole's GameBoy, which has
  `attach(&icd)`: its P1 and its finished lines go there, not to sgb.*. The Game Boy is caught up to the CPU's clock
  before each access and at each line's end: master / 5 (register $6003) on the first model, a
  20.97152 MHz crystal (2883584/2953125 of the master clock, exactly) on the second.
- **The boot ROM must run** (it sends the header, which starts the program's work): no file, no
  real one. Two of the user's four are SameBoy's replacements, not Nintendo's; both kinds work.
  The program starts the Game Boy twice (12 header packets).
- **Sound:** the Game Boy's and the SNES's are resampled apart and added. While the Game Boy is held
  in reset its APU still ticks, to keep the two streams together. Their balance is not measured on hardware.
- Two SNES pads (12 buttons, sgb_pad); four players would need the SNES's multitap, which the core has not.
  Reset is the SNES's button.
- **Found on the way:** SNES brightness 0 is black, not 1/16; damaged SNES states could index outside
  tables (now checked; snes_fuzz_test).
- Tests: super_game_boy_test (the chip alone; with the dumps, a game assembled in the test, and pictures of
  Pokemon Red and Link's Awakening on both), determinism_test, gb_fuzz_test.

## Screen effects (M37)
- EmulatorView draws the picture either as before (a plain image node) or with ScreenEffectNode, one
  shader pass at the screen's own resolution. SystemInfo::screen says what the console was seen
  on: Tv (NES, SNES, Super Game Boy), Lcd, LcdColor. Settings view/tvEffect, view/lcdEffect: 0-3, off by default.
- **TV:** each line filtered along its length (colour wider than brightness, in console dots, so the SNES's
  512-wide modes blend), in linear light; a beam (1 - d^2)^e whose e falls with brightness, scaled so that
  a line gives the same light whatever its width; a mask of red, green and blue stripes that keeps
  the average; a glow; strong adds the curved glass. Lines and mask fade out when there are too few screen pixels.
- **Handheld:** the grid is averaged over each screen pixel (even at any size). First Game Boys: the
  lines show the panel (the palette's lightest shade) and dark pixels cast a shadow; Color: dark lines and RGB stripes.
- The shaders are kept baked (.qsb, readable from Qt 6.4): tools/bake_shaders.sh after a change. The
  vertex shader needs the "batchable" variant (-b), or Qt Quick draws nothing.
- Not with the software renderer. Screenshots are taken without the effect.
- (Fixed on the way: a rare crash of Qt 6.4's Shape item with the software renderer; ControllerMap's lines are rectangles now.)
- To look at them in the sandbox: Xvfb and OpenGL (llvmpipe), QQuickWindow::setGraphicsApi(OpenGL), grabWindow().

## Race mode (M38)
Agreed with the user on 2026-12-22: one player at a time. Live races against other people: not for
now (his choice). A "ghost" (the best run in a small window) was proposed for later; not answered.
- **A race is a recording under rules** (frontend/race.h, kRaceRules 1): the game's file without mods, a
  clean power-on, every option with `needs_reload` as a new console has it (so no Super Game Boy or
  boot ROM), no states, cheats or fast-forward. Options that only change the picture or sound stay free.
  A new option that changes a game MUST be `needs_reload`, or races are no longer fair.
- **That needs states free of picture and sound settings**: the Game Boy's "hardware clicks" changed the
  output filter kept in the state, so recordings where it was switched on the way did not replay. The
  state now always follows the clean output (Apu::mix); movie_test switches every such option during a run.
- **The file** is a .nkr with race.* header lines (rules, splits, finish, real time, pauses): older
  versions replay it as a plain recording. It ends at the finish. In <data>/races/<system>/. The best run
  and its splits are read from the files; there is no other record.
- **Session**: start_race() waits paused at power-on, finish_race() pauses and writes, may go on and be
  written again ("That wasn't the finish"); unfinished races leave nothing.
- **check_race()** replays a run on its own console, off the interface thread, and says why it is not
  valid. It cannot prove that a person played, nor where a game ends; the interface says so. The real time
  and pauses are the runner's computer's word. Checking needs the same Nukora version if a core changed.
- Runs come from strangers: Movie::parse bounds everything (it trusted input counts beyond
  InputState::kMax and any length before); movie_test feeds it damaged files.
- **Interface**: Backend.race (countdown, parts, results, watch, check). Splits: Space (unless a control
  uses it), F1, or the right stick's click; F2 undo; F3 finish. With named parts the last split is the finish.
  Ctrl+L and the back arrow open the menu during a race instead of leaving.
- **The controller display** (View > Show the controller) shows what the console sees, by Role, so it also shows a
  watched run's buttons. First player only.
- **LiveSplit** (frontend/qt/livesplit.*, race/liveSplit, off by default): the runner's own LiveSplit is told
  what the race does, over its named pipe (Windows) or its TCP server (127.0.0.1:16834), tried in turn every 2 s.
  Its game time is held (pausegametime) and set from our frames. Left-out parts are skipsplit. Tested against a
  stand-in only. Not built in: livesplit-core is Rust, and only replaces the timer.
- **Crash found by the user in the countdown** (fixed): signed in to RetroAchievements, the game's load can finish
  in rc_client_idle() while paused, which reads memory; the race had just rebuilt the console, and
  the regions were the old one's. Achievements::look() now runs before idle(). Rule: whoever reads a
  console's memory outside doFrame looks up its regions first.
- The countdown waits while a menu or dialog is open.
- **The controller's drawings** (Xbox or PlayStation, view/controller 1 or 2): from TheHoodieGuy02's "8th Gen Console
  Vector Gamepad Collection" (OpenGameArt, CC0, no logos), recoloured by tools/make_controllers.py into three
  pictures each (body, buttons, buttons pressed); ControllerView clips each button's piece out of them.
  GamepadViewer's art states no licence, so it was not used. A press lights the button of the player's own
  mapping (Backend::padPlaces); a watched run uses the default mapping.
- Game time counts frames x the console's rate; with display sync the game may run up to about 0.5% off real time.

## Roadmap to 1.0 (agreed with the user, 2026-12-17)
- v0.5.0 SNES: the remaining chips SPC7110, CX4, OBC-1, ST010/ST011 (ST018,
  the ARM one, optional); S-RTC, Satellaview, Sufami Turbo and the rest only
  if someone asks. The distribution build (HANDOFF.md "For v0.5.0"). The
  speedrun groundwork (see "Speedrunning"): input recording and bit-exact
  replay, a determinism test per core (record, replay, compare the state), a
  frame-count timer. The user starts the website around then.
- v0.6.0 Game Boy and Game Boy Color: see "Game Boy plan" below.
- v0.7.0 the visual overhaul (the user's sketch, to be described), the Super
  Game Boy (needs the GB core and the SGB boot ROM), and the race mode's
  interface (built with the new UI, not twice).
  Shaders and screen effects per console (asked for on 2026-12-22: authenticity; done, M37).
- v0.8.0 Game Boy Advance (BIOS from the user or an open replacement).
- v0.9.0 polish, website, donation page.
- v1.0 the N64 (swapped with the GBA: by far the biggest core; its RDP likely
  needs GPU compute), extra polish, reported bugs.

## Game Boy plan (agreed with the user, 2026-12-21)
One core for both consoles (the GBC is a GB with more hardware), shown as two
systems ("gb", "gbc": library, saves, box art, RA consoles 4 and 6).
Decisions:
- Timing: the CPU drives in M-cycles (one bus access each); PPU, timer, APU
  and DMA catch up per M-cycle (PPU per dot). The PPU is a pixel FIFO (mode 3's
  length varies with sprites, SCX and the window; mid-line writes matter).
- Boot ROMs optional (firmware folder: dmg_boot.bin, cgb_boot.bin). Without
  one, the post-boot state is set directly; with one, the logo and its exact
  timing.
- DMG games: DMG green or grey palette by default (and custom). The CGB's
  automatic colourisation of DMG games is an option that needs the user's
  cgb_boot.bin (its palette tables are Nintendo's, not shipped): without the
  file the option is disabled and says why, and DMG games fall back to the
  chosen DMG palette.
- LCD ghosting / frame blending: a toggle in v0.6.0 (for flicker and
  transparency games); the broader visual polish waits for v0.7.0.
- Rumble: only if trivial, a minimal hook on the core (MBC5 rumble carts'
  motor bit, as a per-frame value the frontend can read); the frontend does
  nothing with it until it has rumble support.
- Out of v0.6.0: link cable (local or online), Printer, Camera, frontend
  rumble, Super Game Boy (v0.7.0).
- Determinism as for every core: no padding in saved structs
  (tools/check_state_padding.py DIRS), the MBC3 RTC from Console::set_clock_time,
  test ROMs in determinism_test.
Milestones:
- M28 SM83 CPU: SingleStepTests sm83 (cycle-by-cycle bus activity), blargg
  cpu_instrs, instr_timing.
- M29 system without picture or sound: memory map, interrupts, HALT bug, OAM
  DMA, timer (with its quirks), joypad, serial (no partner), MBC none/1 (and
  multicarts)/2/3+RTC/5, battery saves with the clock. mooneye acceptance +
  MBC tests, blargg mem_timing, halt_bug.
- M30 DMG PPU and first games: pixel FIFO, STAT quirks, window, sprites;
  frontend (.gb, input, DMG palettes, ghosting toggle). dmg-acid2, mooneye PPU,
  mealybug-tearoom as far as it goes.
- M31 APU: four channels, frame sequencer, quirks (zombie mode, length edge
  cases, wave RAM). blargg dmg_sound, SameSuite APU.
- M32 CGB: double speed, VRAM/WRAM banks, HDMA/GDMA, palettes, BG attributes and
  priority, DMG compatibility mode (colourisation with cgb_boot.bin), .gbc,
  colour correction. cgb-acid2, SameSuite, blargg cgb_sound, mooneye CGB.
- M33 around the core: save states, recordings, RA memory regions (RA's
  layout), Game Genie / GameShark, No-Intro names for box art, controller
  drawing, speed benchmark.
- M34 compatibility: the user's games on Windows; MMM01, HuC1, HuC3 if a game
  needs them; release v0.6.0.
Test data (never zipped): the c-sp/game-boy-test-roms release zip from the
user (blargg, mooneye, SameSuite, acid2, mealybug); SingleStepTests/sm83
(JSON) cloned in /tmp with the user's OK; optional boot ROMs and the user's
games for regressions.

## Game Boy: the SM83 (M28)
- gb/core/sm83.*: every M-cycle is one Bus call (read, write, idle with the
  address the chip drives: INC/DEC rr put rr there, for the OAM bug later).
  Modelled as "fetch, then execute"; interrupts sampled between instructions.
  - EI: IME on after the next instruction (ei_delay_ counts 2 steps; DI in
    between cancels it); RETI: at once.
  - Dispatch: 5 M-cycles; the vector is chosen after PC's high byte is pushed,
    so a push that overwrites IE can cancel it (jump to $0000, no IF cleared):
    mooneye ie_push passes.
  - HALT: wakes on IE & IF, IME or not; with IME off and an interrupt already
    pending it does not halt and the next fetch repeats a byte (the HALT bug).
  - STOP: skips the byte after it and stops the CPU (Sm83::stopped, cleared by
    the console: a button on the DMG, the speed switch on the CGB in M32).
  - The 11 undefined opcodes lock the CPU until power-off.
- SingleStepTests: HALT and STOP are compared on registers only (the suite
  gives both three cycles and PC+1); internal cycles are compared by position
  only (the suite puts the last bus address there).
- gb/core/timer.*: the 16-bit counter, TIMA on the falling edge of
  (selected bit AND enable), so DIV and TAC writes can count; the $00 cycle
  after an overflow and the reload cycle with their write rules. All of
  mooneye's timer tests pass.
- gb/core/gameboy.*: the system so far: each CPU cycle first ticks the rest,
  then accesses. Cartridge: no MBC and MBC1 (M29: the rest). Serial: internal
  clock on counter bit 8's falling edge, no partner (shifts in 1s); what is
  sent is kept for tests. Unmapped and CGB-only registers read $FF and ignore
  writes (kIoReadMask): blargg's cpu_instrs checks $FF4D to tell a CGB, and
  went for a speed switch while that read back 0. The screen is only a line
  counter (LY, V-blank) and STAT's mode from it, until M30.
- Hand-over state without a boot ROM: DMG-CPU B/C registers, timer counter
  $ABCC, LCDC $91, BGP $FC, IF V-blank.
- Tests: sm83_singlestep, gb_blargg_cpu_instrs, gb_blargg_instr_timing,
  gb_mooneye_* (the 32 that pass; the list in CMakeLists.txt grows each
  milestone). gb_test_runner reads blargg's serial text and mooneye's
  Fibonacci registers. Speed: about 100x real time on this machine (no picture
  or sound yet).
- Not yet: blargg halt_bug, the boot ROM, OAM DMA, the OAM bug, MBCs other than
  MBC1, joypad buttons, the PPU, the APU, the Console adapter (M29-M33).

## Game Boy: the system (M29)
- Cartridge (gb/core/cartridge.*): MBC1 (bank1 5 bits, zero checked on 5 bits;
  bank2 = RAM bank or ROM bits 5-6; mode 1 applies bank2 to $0000 and RAM),
  MBC1M (1 MiB with a second logo at $40104: 4 ROM bits), MBC2 (512 x 4 bits,
  top nibble reads 1, address bit 8 selects the register, ROM bank 0 -> 1),
  MBC3 (7-bit bank, 8 for the MBC30 when ROM > 2 MiB or RAM > 32 KiB; RAM
  banks; RTC regs $08-$0C), MBC5 (9-bit bank, 0 allowed; RAM enable needs
  exactly $0A; rumble carts $1C-$1E: bit 3 of the RAM bank = the motor, RAM
  banks 0-7). Refused by name: MMM01, MBC6, MBC7, Pocket Camera, TAMA5, HuC1,
  HuC3 (M34 if a game needs them).
- MBC3 clock: counts emulated M-cycles (1,048,576 a second; the console calls
  tick_rtc() per single-speed M-cycle, also in CGB double speed later), so a
  recording replays it. Each register counts in its own width and carries
  only at its real limit (63 s -> 0 without a minute); halt bit stops it;
  writing seconds restarts the second; writes update the latched copy too;
  latch = 0 then 1 on $6000. Battery file: RAM, then the VBA-M/BGB footer
  (5 + 5 registers as u32 LE, then a 64-bit Unix time; a 44-byte one with a
  32-bit time is read too); loading advances the clock by now - saved time.
  The frontend passes "now" (M33: and kMovieClock-style fixed time for
  recordings, through Console::set_clock_time).
- Rumble: GameBoy::rumble() = the share of the last frame's M-cycles the
  motor was on (the user's "minimal hook"); nothing uses it yet.
- OAM DMA: a write to $FF46 starts the transfer 2 M-cycles later (a restart
  lets the old one run until then); one byte per M-cycle for 160; while it
  runs OAM reads $FF and ignores writes, and a CPU access to the bus the DMA
  reads from (external: cartridge/WRAM, or video RAM) gets the DMA's byte
  (writes dropped). Sources $E000+ read the WRAM behind the echo. All of
  mooneye's DMA tests and the instruction timing tests that use DMA
  (call/jp/ret/rst/push/add_sp_e/ld_hl_sp_e) pass.
- Joypad: P1 lines = the selected groups' buttons (0 = pressed); a line going
  low requests the joypad interrupt and ends STOP. STOP clears DIV and, with a
  button already held on a selected line, does not sleep.
- Boot ROM (optional, 256 bytes, GameBoy::set_boot_rom): mapped at $0000-$00FF
  until a write to $FF50 with bit 0 set; runs from $0000 with everything at
  zero. Without it, the hand-over state: registers, timer counter $ABC8, P1
  both groups selected ($CF), the APU registers (NR10 $80 ... NR52 $F1),
  LCDC $91, BGP $FC, IF $E1. The frontend will look for dmg_boot.bin in the
  firmware folder (M30).
- Timing findings (each pinned by a mooneye test):
  - DIV reads the counter after the M-cycle's count; the hand-over counter is
    $ABC8; the serial port shifts one M-cycle *before* counter bit 8 falls
    (boot_div, div_timing and boot_sclk_align allow only this combination).
  - TAC: switching the timer on in the very M-cycle the newly selected bit
    falls counts that edge (unless the old setting already counted it); the
    disable glitch stays as it was (rapid_toggle: the interrupt lands on the
    iteration the test expects, BC = $FFD9).
  - EI; EI: the second EI does not restart the delay (ei_sequence).
- Tests: gb_system_test (RTC, rumble, refused types, joypad + STOP, boot ROM
  hand-over, a reloaded state runs identically); gb_mooneye_* now registered
  by glob (all acceptance except ppu/ and the -dmg0/-mgb/-sgb/-sgb2/-S boot
  tests, plus emulator-only mbc1/mbc2/mbc5); gb_blargg_mem_timing(_2).
  gb_test_runner also reads blargg's result from cartridge RAM ($A000 status
  behind DE B0 61).
- Left for M30 (needs the screen): blargg halt_bug (its cart has no RAM, so
  the result is only drawn: M30 adds a screenshot check against the zip's
  reference PNGs), rtc3test and mbc3-tester (both draw their results), the 12
  ppu/ acceptance tests, the OAM corruption bug (blargg oam_bug).

## Game Boy: the PPU (M30)
- gb/core/ppu.*: dot by dot (4 per M-cycle), the hardware's pixel FIFO:
  fetcher steps of 2 dots (tile number, low byte, high byte), a push when the
  BG FIFO is empty, one pixel out per dot; the first fetch of a line thrown
  away (6 dots); SCX & 7 pixels discarded; the window restarts the fetcher
  (WY latched when LY = WY at a line start; WX < 7 discards); a sprite due at
  the next pixel stops output while the fetcher finishes its tile, then
  takes 6 dots; sprites mix in a FIFO where an earlier sprite keeps its
  pixels (DMG priority: X, then OAM order); 10 sprites per line from an OAM
  scan of 2 dots per entry. Registers read at the step that uses them, so
  mid-line writes land where they fall.
- Timing pinned by mooneye (each constant in ppu.cpp says which test). With
  the user's OK the test suites' sources were cloned to /tmp (mooneye-test-
  suite, mealybug-tearoom-tests) and read as documentation; lcdon_timing and
  lcdon_write_timing state whole tables of reads/writes, rebuilt here by small
  harnesses (not kept: they drove the core with built ROMs) until every entry
  matched:
  - LY changes at dot 0, STAT shows mode 2 from dot 4, mode 3 from 84; the
    mode-2 interrupt source rises at dot 0 (line 144 too).
  - LY = LYC reads false during a line's first M-cycle.
  - Pixels reach the LCD 3 dots after the FIFO's own timing (kPixelLatency,
    the best fit for mealybug's mid-line writes); the mode-0 interrupt rises
    as the last pixel leaves the FIFO; STAT shows mode 0 with the last pixel.
  - V-blank (mode 1, its interrupt, the frame handed over) at line 144 dot 0;
    line 153 reads LY 0 from dot 4.
  - LCD on: line 0 starts at dot 7 (449 dots: "the PPU is late by 2
    T-cycles"), no OAM scan (mode 0 shown, OAM open), drawing from dot 84 as on
    other lines; the first frame is not shown. The LY = LYC comparison runs at
    once (its interrupt requested in the write's own M-cycle).
  - LCD off: LY 0, mode 0, the picture blank; the comparison stops with its
    result kept, the STAT line keeps only that source (stat_lyc_onoff).
  - The DMG's STAT write bug: a write while in H-blank, V-blank or with
    LY = LYC requests the interrupt (in the write's M-cycle).
  - Reads: VRAM locked from dot 80 (before STAT shows mode 3), OAM from dot 0
    (before STAT shows mode 2), both until mode 0. Writes: VRAM only in mode 3
    as STAT shows it; OAM during the scan's dots 4-79 and mode 3 (so a write in
    the line's first M-cycle or at dots 80-83 lands).
  - Sprites: each stops the pixels for 6 dots, plus, for the first sprite in
    a tile column, 5 - ((X + SCX) mod 8) dots if positive; a stop at the
    line's first pixel also takes the 3 latency dots once. Checked against all
    105 cases of intr_2_mode0_timing_sprites' table (the extra dots, relative).
- Without a boot ROM, VRAM also gets what the boot ROM leaves: the header's
  logo (tiles 1-24, each nibble doubled), the (R) tile (25) and their map
  ($9904-$992F); mealybug's tests draw with the (R).
- GameBoy::run_frame runs until the PPU finishes a frame (or a frame's time
  with the LCD off).
- GbConsole: system "gb" (.gb; the registry also checks the logo bytes at
  $0104); 160 x 144 square pixels at 4194304 / 70224 = 59.73 fps; options
  "palette" (green #9BBC0F..#0F380F, grey, Pocket #C4CFA1..#1F1F1F),
  "lcd_ghosting" (each channel halfway to the last frame), "boot_rom"
  (dmg_boot.bin from the firmware folder; missing = start without it);
  silence at 48 kHz until M31; CGB-only games refused by name ($0143 = $C0;
  dual-mode ones run as DMG until M32). Regions: wram ($C000), hram ($FF80),
  sram = the cartridge's save block (persistent as .sav with a battery).
  Reset = power cycle (the DMG has no reset button).
- The battery block is RAM followed by the 48-byte clock footer (MBC3
  clock carts), one .sav as VBA-M, BGB and mGBA write it, so their saves load.
  The footer's time is UTC seconds: the host's at power-on plus emulated
  seconds (a recording's fixed clock instead). "The file follows the state":
  rewritten when the game sets or latches the clock and once an emulated
  minute; a footer the frontend changed is taken in at the next frame, the
  clock moved on by the time since it was written.
- Qt: Settings > Video > Game Boy: palette, LCD ghosting, "Show the Nintendo
  logo at start" (greyed out, saying where dmg_boot.bin goes, when it is not
  in the firmware folder); kept in settings.ini (gb/palette, gb/ghosting,
  gb/bootRom). Box art: libretro's "Nintendo - Game Boy". Not yet: the
  controller drawing (the NES one shows), RetroAchievements, cheats (M33).
- Tests: gb_console_test (registry, palettes, ghosting, silence rate,
  controls, states, the .sav region and its footer, refusals); gb_test_runner
  --expect ref.png (the screen, after LD B,B or at the end of the time) and
  --keys (rtc3test's menu); common/tests/png_read.h (reads all 542 reference
  PNGs of the zip identically to Pillow: grey 1/2/4/8-bit, palette, RGB(A)).
  Registered: gb_dmg_acid2, gb_blargg_halt_bug, gb_mbc3_tester,
  gb_rtc3test_{basic,range,sub_second}, gb_mealybug_m2_win_en_toggle, the
  mooneye PPU tests that pass; determinism_test runs cpu_instrs, rtc3test,
  dmg-acid2. Speed: cpu_instrs' 53.5 emulated s in 1.9 s here (~28x).
- Not passing yet:
  - mooneye hblank_ly_scx_timing-GS against intr_2_0_timing: the first needs
    the mode-0 interrupt one M-cycle earlier relative to LY, the second its
    distance from the mode-2 interrupt as it is; every model tried (moving
    the mode-2 source, sampling interrupts in an instruction's last cycle)
    breaks other tests. intr_2_0 (verified on every model) kept.
  - mooneye intr_2_mode0_timing_sprites: the sprite penalties match its table
    relatively, but with mode 0 at the dot the other tests need, the rounding
    to M-cycles puts test #00 (one sprite at X=0) one cycle over. Moving mode
    0 to the start of its M-cycle (allowed by lcdon_timing) fixes the rounding
    but breaks intr_2_mode0_timing/intr_2_oam_ok_timing in the post-boot
    alignment.
  - mealybug-tearoom: 23 of 24 DMG screenshots differ (52,972 pixels in all;
    40,243 before the LCD-on line started at dot 7, which lcdon_timing needs).
    Mostly where a mid-line write lands; the window tests (WX changes, WIN_EN
    off mid-window: "the window stops at the end of its tile", from mealybug's
    PPU notes) are not modelled. Not worth more before the CGB (M32); worth a
    focused pass later (the M34 compatibility milestone or after v0.6).
- Games here (the user's, gb/tests/roms/games, never zipped): Pokémon Red and
  Link's Awakening (the user played both on Windows: "work like a charm").
  gb_game_pokemon_red / gb_game_links_awakening check the screen's CRC at a
  point of each opening (Oak's speech; the name screen), pictures checked by
  eye when recorded; both games are in determinism_test.

## Game Boy: the APU (M31)
- gb/core/apu.*: clocked per M-cycle by GameBoy::tick (squares and noise in
  M-cycles, the wave channel in 2-clock steps); the frame sequencer steps on
  DIV bit 4's (counter bit 12) falling edge, also from a DIV write: lengths at
  steps 0, 2, 4, 6, sweep at 2 and 6, envelopes at 7; power-on makes the next
  step 0.
- Quirks (all of blargg's dmg_sound passed at the first run):
  - length enabled in the first half of a length period (the next step will
    not clock lengths) is clocked at once; a trigger then with length 0 loads
    max - 1;
  - sweep: overflow check at trigger (shift != 0) and twice per sweep step;
    clearing NR10's negate after a negated calculation disables channel 1;
  - power off clears $FF10-$FF25 and the channels, but the DMG keeps the
    length counters and lets NRx1's length be written while off; wave RAM
    stays reachable;
  - wave RAM while channel 3 plays: the CPU reaches only the byte the channel
    read in the CPU's own M-cycle's last 2-clock step (read_age == 0), else
    reads $FF / writes nothing; re-triggering just before a read corrupts the
    first 4 bytes (the byte, or its aligned 4); the first read after a trigger
    comes 6 clocks late;
  - "zombie mode" on NRx2 writes while playing (the common formula; nothing
    here tests it); DAC off (NRx2 & $F8 = 0, NR30 bit 7 = 0) stops the channel.
- Mixing: each DAC maps 0-15 to -15..15 (off: 0), NR51 pans, NR50 scales
  (1-8); averaged over 8 M-cycles (131072 Hz), a high-pass filter as the
  console's output capacitor (0.99866 a sample), x48 (four channels at full
  volume: +-23040). GbConsole resamples 131072 -> 48000 Hz with the SNES's
  StereoResampler (band-limited, rate scale for A/V sync).
- Post-boot: power on, channel 1 on and silent (the boot "ding" over), the
  registers of Pan Docs' table (NR50 $77, NR51 $F3, NR52 $F1).
- Tests: gb_blargg_dmg_sound_* (the 12 singles, cartridge-RAM verdicts) and
  gb_blargg_dmg_sound (the combined ROM against its screenshot, 36 s);
  gb_console_test's tone check (channel 1 at value 1750: 439.8 Hz measured
  from the output's zero crossings, both sides equal, silence when NR52 is
  off). gb_play (not a test) writes a ROM's sound to a WAV.
- SameSuite's APU tests: see M34.
- Found while registering: the M30 screenshot tests (gb_dmg_acid2,
  gb_blargg_halt_bug, gb_mbc3_tester, gb_rtc3test_*, gb_mealybug_*) had been
  inserted into the NES blargg section of CMakeLists.txt (a first-match edit),
  so they never ran in ctest (here: the NES ROMs are absent; on the user's
  machine they would have run with a broken path). Moved into the Game Boy
  block; all pass.

## Game Boy: the Color (M32)
- Model: GameBoy::set_model(Dmg | Cgb) before load. A CGB boot ROM is 0x900
  bytes (mapped at $0000-$00FF and $0200-$08FF); it runs in CGB mode until
  it writes KEY0 and unmaps itself, which sets compatibility mode for a DMG
  game (KEY0 bit 2). Without one, the hand-over state: A=$11 F=$80 B=0 C=0,
  then for a Color game D=$FF E=$56 H=0 L=$0D, for a DMG game D=0 E=8 H=0
  L=$7C and B = the title's checksum when the licensee is Nintendo (mooneye
  boot_regs-cgb); P1 $FF; NR52 $F1; DIV counter $2674 (the only value that
  passes boot_div-cgbABCDE, swept). A DMG game without the boot ROM gets the
  boot ROM's palettes for a title it does not know (BG $7FFF $1BEF $6180 $0000,
  sprites $7FFF $421F $1CF2 $0000) with BCPS/OCPS left at $88/$90 (boot_hwio-C);
  the mealybug CGB screenshots are of exactly these colours.
- Registers: VBK, SVBK (0 = bank 1), KEY1 (STOP with bit 0 set switches speed:
  a 2050 M-cycle pause), HDMA1-5, RP (no infrared: bit 1 reads 1), FF72/73
  (read/write), FF74 (CGB mode only), FF75 (bits 4-6), PCM12/34. In
  compatibility mode the Color-only registers read $FF and ignore writes;
  BCPD/OCPD too (unused_hwio-C), VBK reads $FE.
- Double speed: the CPU, the timer/DIV, serial and OAM DMA run at 2x; the
  PPU gets 2 dots per M-cycle instead of 4; the APU's frame sequencer moves to
  DIV bit 5 (counter bit 13) and its mixing stays on real time; the RTC counts
  real time. run_frame's LCD-off / safety limits count real time too.
- DMA: general DMA copies everything at once (the CPU waits 8 M-cycles per
  16 bytes, 16 in double speed: the same real time); H-blank DMA copies
  16 bytes each time a visible line's mode 0 starts, also at once when
  started with the LCD off or in mode 0; writing bit 7 = 0 stops it (HDMA5
  then reads bit 7 set with the blocks left). Source/destination masks per
  gdma_addr_mask.
- PPU: frames are u16 now (DMG: the shade 0-3; CGB hardware: $8000 |
  BGR555). Palette RAM 2 x 64 bytes, auto-increment even when a write is
  blocked in mode 3 (blocking_bgpi_increase). BG attributes from VRAM bank 1
  (palette, bank, X/Y flip, priority); sprites: bank bit 3, palette bits 0-2;
  OAM order decides overlaps in CGB mode (OPRI bit 0 = 0). Priority: LCDC
  bit 0 off = sprites always on top; else BG attribute priority or OAM bit 7
  puts a non-zero BG colour over the sprite. Compatibility mode: the DMG
  palettes index the colours of BG palette 0 / OBJ palettes 0 and 1. On the
  CGB the mode-2 STAT source at line 144 rises an M-cycle before V-blank
  (vblank_stat_intr-C).
- Frontend: GbConsole(color) is "gb" or "gbc"; the registry sends .gbc and any
  ROM with $0143 bit 7 to "gbc" (an original game named .gbc too), others to
  "gb". "gbc" refuses nothing; "gb" refuses Color-only games by name. Colour
  correction: byuu's formula (R = 26r+4g+2b, G = 24g+8b, B = 6r+4g+22b,
  capped at 960, /4); off = (x << 3 | x >> 2). "colorize" (on "gb") runs the
  game on the CGB model through cgb_boot.bin when the file is there (2304
  bytes), else as a DMG. Settings: "Game Boy Color: colour correction",
  "Colourise Game Boy games (cgb_boot.bin)" (disabled with its reason when
  the file is missing). Box art: "Nintendo - Game Boy Color". States carry the
  model (a colourised state does not load into the DMG game and back).
  State version 2.
- After the user's first Color session (Link's Awakening DX: Chomp's chain
  and the HUD flickering, the HUD when scrolling sideways; faint pops in every
  game's music):
  - The DMG's STAT write bug (a write to STAT in H-blank/V-blank/LY=LYC
    requests the interrupt) was applied on the CGB too, which does not have
    it: games that rewrite STAT from their interrupt handlers (Link's
    Awakening's HUD split does) got extra STAT interrupts. Found by SameSuite
    hdma_mode0 (its halt woke at once). The likeliest cause of both flickers;
    It was not (the user: "didn't seem to fix anything, graphically"), see below.
  - The mode-0 STAT source no longer rises in line 0's first 4 dots after
    V-blank (STAT shows mode 0 there, but the interrupt does not come).
  - HDMA5 written with bit 7 = 0 while an H-blank DMA runs: stops it, and the
    written length becomes the count (writing 0 reads back $80).
  - The pops: each channel's DAC maps 0-15 to -15..+15, so a channel whose
    DAC is on sits at -15 when silent and jumps when a note starts; the
    output capacitor removes the step over ~6 ms: a thump at every note
    (5 ms averages up to 8,600 in Pokémon Red's intro). That is the hardware,
    but it sounds like crackling. New option "sound": clean (default: each
    playing channel centred on its own volume, silent channels at 0; the
    same averages peak at 5,200, the music's bass) or as the hardware
    (Settings: "Game Boy sound: keep the hardware's clicks"). PCM12/34 and
    every register are the same either way.
  - The user's boot ROMs (dmg_boot.bin 256 bytes, cgb_boot.bin 2304: both
    SameBoy's free boot ROMs, by their logo) in gb/tests/firmware (never
    zipped). With them: gb_boot_dmg (dmg-acid2 after the logo), gb_boot_cgb
    (cgb-acid2), gb_boot_cgb_dmg_acid2 (a DMG game colourised; matches the
    CGB screenshot), gb_game_links_awakening_colorized (CRC of the beach at
    30 s; pink, as the real CGB colours it). cpu_instrs passes after either
    boot ROM. gb_test_runner --boot <file>.
  - Then with the user's Link's Awakening DX and Pokémon Crystal (played
    here through a scratch harness: scripted input, save states, contact
    sheets of frames): the HUD shifted 4 pixels left on every other frame
    while the screen scrolled sideways. The window (WX = 7) started at pixel
    0 before the background's SCX & 7 discard had run, and the leftover
    discard ate the window's first pixels. Fixed: starting the window resets
    the discard (7 - WX below 7, else 0). Same bug on the DMG (Link's
    Awakening too). gb_system_test test_window_fine_scroll (both models).
  - Chomp's (BowWow's) chain: the game puts 2 links in OAM on one frame and
    3 at other positions on the next (and swaps another object in and out of
    a slot): its own flicker, shown frame for frame as OAM holds it; the
    real LCD's slowness blended it (the game's makers call it a
    "semi-translucent chain"). The user, ghosting on: several faint balls,
    flickering. The ghosting blended each frame with the last *shown* (already
    blended) picture, so a sprite drawn every other frame pulsed between 1/3
    and 2/3; now it blends with the last frame as drawn: a steady half
    (gb_console_test checks a picture inverted every frame).
  - Win+Shift+S (the snipping tool) dropped the game to ~50 fps: with display
    sync the emulation thread stepped only on the display's ticks, and the
    1.5-period fallback never fired for ticks that came merely late. Now
    EmulationThread keeps the console's own schedule beside the ticks: a step
    of its own whenever the ticks fall half a frame behind (lead capped at one
    period; a stall of over 4 periods is forgotten, not caught up).
    emu_thread_test: slow ticks (33/s) still give the console's 50 steps/s.
    Applies to every console.
    That first version (one zip, never released) was wrong twice: against the
    console's exact rate, a 60 Hz screen gave NES/SNES games a slipped-in step
    every 3-5 s (a skipped frame); and ticks at 50/s gave 66.7 steps/s (a late
    tick after an own step lost its credit). Now SyncClock
    (frontend/frame_pacer.h): ticks up to 0.5% slow lead alone (2% at first: the user saw
    58 fps under the snipping tool), slower ones are filled to 59.4-60 steps/s; frame_pacer_test simulates 10 minutes of each.
    The diagnosis was doubtful too: on the user's 180 Hz screen backend.cpp
    already catches up missed refreshes and turns sync off when presents get
    slow. Likelier: Windows 11 stops honouring timeBeginPeriod (and may slow
    the process) while a window is fully covered, as by the snipping overlay
    (Microsoft's timeBeginPeriod page). refuse_power_throttling()
    (emu_thread.cpp, SetProcessInformation) opts out; compiled here with
    MinGW, **unconfirmed on Windows**. If it still drops: nukora.log's "slow
    step" / "interface thread blocked" lines.
  - The user again: the flicker is there WITHOUT ghosting, and on other
    entities as they move. Checked with ghosting off: 8,495 sprites over
    several scenes drawn exactly as OAM says, 0 differences. The game does it:
    its frame counter ($FFE7, +1 every frame) picks the frame. The chain is
    3 links on even frames and 2 on odd ones (600 of 600); the shadows (tile
    $26) are written behind "LDH A,($E7); AND 1; RET NZ" (file offsets $1AE9E,
    $579BE with XOR C, $B5DA). On a sharp fast screen (the user's: 180 Hz) that
    is a plain 30 Hz flicker; the real LCD smeared it. Not an emulation bug;
    the answer is LCD ghosting.
  - ctest: gb_game_links_awakening_dx (the storm at 15 s), gb_game_pokemon_crystal
    (Suicune at 40 s); Crystal in determinism_test.
  - SameSuite's sources (cloned to /tmp with the user's OK, read only) settle
    hdma_lcd_off / hdma_mode0 (both pass now). Its APU tests check the NRx2
    write glitch and channel timing (see M34: most failed for another reason).
- gb_test_runner: --model dmg|cgb (default: the CGB for Color-only ROMs);
  CGB screenshots compare as (x << 3 | x >> 2), as the references were made.
- Still failing on the CGB: cgb-acid-hell (2 pixels at x 80 lines 68-69);
  SameSuite interrupt/ei_delay_halt (no verdict), the two
  SGB tests (no SGB), and the APU tests left in M34; mealybug on the CGB 1 of 27, as on the
  DMG (task: mid-line writes).
- Not tested here: double speed and HDMA in real games, the colourisation
  palettes (needs cgb_boot.bin), the CGB boot ROM's hand-over timing.

## Game Boy: around the core (M33)
- The user confirmed M32 on Windows: the snipping-tool drop is gone but for a
  dip to 58 fps, which was SyncClock's 2% slack (59.73 / 1.02 = 58.6): now 0.5%.
- Colours against SameBoy (the user: SameBoy's far more saturated, even with
  Nukora's correction off): SameBoy has its own correction modes, "Modern -
  Balanced" by default, so the two are not the same setting. Nukora's raw
  colours are the cgb-acid2 reference's. Nothing changed.
- memory_regions(): whole memories unmapped (wram, vram, oam, io, sram), and
  mapped windows for cheats: wram_c000, wram_d000 and sram_a000 (the bank the
  game has in place: `data` moves, ask every frame), hram; single banks at
  $80-$8F:A000 (cartridge RAM) and $91-$97:D000 (work RAM). Before, the
  Color's 32 KB were one region mapped at $C000, over $E000-$13FFF. "io" is a
  copy taken after each frame.
- Achievements::memoryMap(): rcheevos' consoleinfo.c layout. Work RAM bank 1
  always at $D000, banks 2-7 at $010000 (gbc), cartridge RAM bank 0 at $A000,
  banks 1-15 at $016000, without the MBC3 clock footer; VRAM, OAM, echo, I/O,
  $FFFF. The cartridge's ROM is not given (reads 0).
- Cheats: Game Genie XXX-XXX(-XXX) = ROM read patches in GameBoy::read (not
  while the boot ROM is mapped); GameShark TTVVLLHH, TT 00/01 the bank in
  place, 80-8F a cartridge RAM bank, 90-97 a work RAM bank. Checked in Link's
  Awakening DX: 01305ADB 01065BDB = 6 hearts (drawn at the next HUD redraw).
- Box art: "gbc" games missing from No-Intro's Game Boy Color list are looked
  up in the Game Boy one (Pokemon Yellow is there).
- art/gameboy.svg: "Gameboy.svg" by vorre (Open Clip Art, CC0), from the user;
  cleaned like the other two (the Nintendo GAME BOY wordmark, the blurred
  shadow and Inkscape's data removed, <use> expanded, cropped), credited in
  Help > Credits. Tall, so ControllerMap has a `beside` layout: boxes left and
  right. (It replaced a drawing of Nukora's own, never released.)
- gb_movie_test: Pokemon Crystal recorded and replayed through the threaded
  Session (clock, battery, double speed): identical.
- core_bench <rom>... (tools/, not a test). Here (2 slow cores, Release): GB
  15-18x real speed, GBC 14-15x, nestest 8x; slowest GB frame 4.4 ms.

## Game Boy: compatibility (M34)
- The lines in the sea when lightning strikes in Link's Awakening DX's intro
  (the user's SameBoy screenshot) are not the game's: 1,816 palette changes in
  500 frames, none while a picture is drawn. The flash alternates two
  palettes, and SameBoy's "Accurate" frame blending mixes two frames 1/3 : 2/3
  the other way round on odd and even lines, swapped every frame. Our two raw
  flash colours mixed so come close to the screenshot's (which has its colour
  correction on top). Now an option: LCD ghosting Off / Simple / Realistic
  (core option lcd_ghosting 0/1/2; setting gb/ghosting, "true" from test
  builds = Simple).
- **PCM12/PCM34 ($FF76/$FF77) were broken since M32**: Apu::read tested
  addr >= $FF30 (wave RAM) first and read past regs_. Found by gb_fuzz_test
  with -D_GLIBCXX_ASSERTIONS. SameSuite went from 9 to 21 at once: M32's "most
  still fail, they check sub-M-cycle timing" was wrong, they read these.
- With them readable: a square's first duty step comes 2 M-cycles late from
  silence, 1 when already playing; the noise channel's 1 and 2. SameSuite 34
  (all registered); blargg dmg_sound/cgb_sound still complete. Left: duty
  phase, the CGB's NRx2 write glitch, frequency changes mid-step, revision
  tests (cgb0/B/DE variants), SGB (2), ei_delay_halt.
- gb_fuzz_test: random ROMs under every header, garbage battery files,
  damaged states, options switched while running. Sanitizers (ASan, UBSan,
  libstdc++ assertions): 1,500 ROMs and 5,838 damaged states clean. Before the
  fixes a damaged state could corrupt memory: Archive::require() lets a core
  refuse impossible values (used by the GB core), Archive loads bools as 0/1,
  the cartridge RAM loads in place and only at its own size.
- State files end with "CRC3" + crc32 of the rest (all consoles); states
  without it still load.
- MMM01, HuC1, HuC3: still refused by name; no game of the user's needs them.
- Mods turn achievements off on purpose (the user asked).

## The name (after M27)
- The project was called Nemu (a working title) until v0.5.0; the user named it
  **Nukora**: luck, fortune and the sky (運, 福, 空), after the usual reading of
  "Nintendo" ("leave luck to heaven"). Every "Nemu" became "Nukora": the license
  header, the program (nukora-qt, nukora), the QML module (qrc:/qt/qml/Nukora),
  CMake options (NUKORA_*), nukora.log, the icons (frontend/qt/icons/nukora.*),
  the user agents. Kept working for what players already have:
  - the data folder: a default `...\Nemu` is moved to `...\Nukora` at the first
    start when the new one does not exist yet (frontend/paths.*
    adopt_legacy_data_dir; logged), so saves, states, library, settings and the
    RetroAchievements token carry over; NEMU_DATA_DIR still works;
  - state files: written with "NUKOSTAT", "NEMUSTAT" still read (common_test);
  - the test console's files: "NUKOTEST" (tests only).
  The SNES test ROM header title stays 21 characters ("NUKORA SYSTEM TEST").
  README.md was rewritten for players; the build and test-ROM details moved to
  CONTRIBUTING.md. Tests: paths_test (the move), common_test (old states).

## Speedrunning (the user's plan, said during M18)
Once Nukora gets donations, the user means to fund prize pools for speedrunning
contests run in Nukora's emulators. What that asks of Nukora (none built yet):
accuracy first (lag frames and load times as on hardware, which is why the
cores stay cycle-timed); a race mode that turns off what changes timing or
gives an edge (save states, rewind/fast-forward, cheats, mods, slow-down;
"no sprite limit" only changes the picture, so it could stay allowed);
input recordings that replay bit-exactly (deterministic cores: no host time
in the emulation, state from power-on, the ROM's hash and Nukora's version in
the file) so runs can be verified; frame counters/timing (emulated frames x
the console's exact rate) alongside real time. Keep cores deterministic and
replay-safe in every milestone.

### The groundwork (v0.5.0, built)
- **Input recordings** (`frontend/movie.*`, `Session::record_movie/play_movie/stop_movie`):
  a `.nkr` file holds the game's CRC-32 and size (after mods), the core options,
  the plugged devices, the cartridge clock's start, Nukora's version, the input of
  every frame (runs of identical frames stored once) with resets as flags, and a
  checksum of the whole save state every 600 frames (10 s). Recording and replay
  both restart the game from power-on: battery saves are not read or written
  (the player's own saves stay untouched), and the cartridge clock (SPC7110's
  RTC-4513) starts at `kMovieClock`, 2000-01-01 12:00:00, through
  `Console::set_clock_time`. Save states and cheats are refused while one runs;
  a reset during a recording is recorded; fast-forward and pause are fine
  (frames are frames). A replay compares each checkpoint, names the first
  10-second stretch that drifted, and gives a verdict at the end; achievements
  are not run during a replay. The input reaches the console through
  `EmulationThread::set_frame_input`, a hook called before every frame, so
  recording works at any fast-forward step size.
- **The run's timer**: `Session::frames_run()` / `run_time()`, emulated frames
  since the load (or the recording/replay) x the console's frame rate, so lag
  frames count as on hardware. The app shows it top right (View > Show the
  timer; always while recording); the SDL program in its title.
- **Determinism, per core**: `determinism_test` runs each game three times with
  the same pseudo-random input (two straight, one from a half-way state) and
  compares state checksums every second. What it found: padding bytes inside
  structs saved whole (`Archive::io` on a struct) are whatever memory held, so
  two runs gave different states. Every such struct now has explicit zeroed
  `pad` fields (same sizes: old states still load); `tools/check_state_padding.py`
  (a ctest where clang++ exists) finds any new gap from the compiler's layout.
  (`std::has_unique_object_representations` cannot check it: it rejects every
  struct holding a bool.)
- Across machines (the user's MMX2 run, recorded on Windows/MSVC, replayed on
  Linux/GCC): the game ran identically, but every checkpoint differed by the same
  CRC delta. A Windows save state showed why: the 3 padding bytes after
  `Dsp::Voice::env_mode` (a u8 enum before an int). `voices_[i] = Voice{}` copies
  a stack temporary: GCC zeroes it whole, MSVC leaves stack leftovers (0x7F) in
  the padding. Setting those 8 bytes to 0x7F in the Linux state gave the Windows
  checksum exactly. The gap finder had skipped enum-typed fields; it now sizes
  enums and fails on any field it cannot size in a struct saved whole.
  `determinism_test` also fills every heap allocation with a changing byte (heap
  leftovers), but stack temporaries like this one only the gap finder catches.
  Recordings made before this fix on MSVC carry the old checksums.
- Achievements during a recording (found by the user in MMX2): a recording
  starts from power-on, which builds a new SNES behind the same Console object,
  and the achievements kept reading the old one's freed memory: false unlocks,
  and likely the 40 fps drop then. `Achievements::doFrame` now compares the
  console's memory regions every frame and follows them.
- Race mode came in M38, below.

## SNES: the picture and the frontend (M18: snes/core/ppu_render.cpp, snes_console.*)
- Scanline renderer with catch-up. Ppu::catch_up() draws the current line up
  to the beam before every PPU register write (Ppu::write calls it first) and
  before STAT77 reads; Snes::line_end() -> Ppu::end_line(v) finishes line v
  (the CPU calls it before V advances). Beam x = (H - 72) / 4 clamped to
  0..256: dots 18-273 are pixels 0-255, so HDMA (H 1104) lands after the line.
  A real H-IRQ write mid-line lands at x 174 (snes_ppu_test).
- Visible lines 1-224 (1-239 with overscan), latched with interlace at the
  frame's start. BG row = line + VOFS (the PPU's one-line offset: games set
  VOFS -1); sprite row = line - 1 - Y; Mode 7 y = line.
- Layers draw per range into per-line buffers (15-bit colour + depth); depth
  tables per mode (kDepth) put sprites between BG priorities; BG3's bit-3
  variant of Mode 1 has its own table. compose() picks main and sub screens
  per pixel (TM/TS, TMW/TSW with the 6 window areas), then colour math
  (CGWSEL clip/prevent regions, CGADSUB per layer, OBJ palettes 4-7 only;
  half not where clipped nor against an empty sub screen, which uses the
  fixed colour), brightness by table. Output is 512 wide internally; a frame
  without hires lines is compacted to 256. Hires: even pixels = sub screen
  (its backdrop CGRAM 0), odd = main.
- Sprites per line at its start (as evaluated on the line before): 32 in range
  from the first (OAMADD priority rotation: (oam_addr >> 2) & 127), the 33rd
  sets range over; slivers fetched last-listed first, the 35th sets time over
  (so the first sprites drop out); drawn in fetch order (later wins: OAM order
  beats priority). X 257-511 not wrapping: out of range; X 256 quirk kept.
  Rectangular sizes flip by square halves. OBJ interlace halves the height.
- Mosaic: one counter from line 1 (Mode 7's vertical uses BG1's bit).
  Offset-per-tile (modes 2/4/6): column 0 never; BG3's map row VOFS3 (H) and
  +8 (V); Mode 4 one entry with bit 15 choosing; bit 13 BG1, 14 BG2.
- Mode 7: bsnes' formula (products masked to 64ths, 13-bit scroll/centre,
  10-bit clip), repeat modes 0-3, flips, EXTBG with bit 7 as priority, direct
  colour.
- Speed: ~300 frames/s for a busy Mode 1 scene with 128 sprites, the whole
  system included (Release, this sandbox). ASan/UBSan clean.
- Not modelled (M19 candidates): the PPU's fetch pipeline within a line (a
  write takes effect at the beam, not a few dots later), VRAM/CGRAM/OAM writes
  during active display going to the PPU's current address, the "early read"
  INIDISP/SETINI glitches, OBJ interlace details, hires colour-math corner
  cases.
- Console adapter (SnesConsole): system "snes" (.sfc/.smc; registry by
  extension, 512-byte copier header skipped for hashes); 8:7 pixels, display
  256 x 224/239 whatever the frame's size; frame rate 21477272.7 / 357366
  (NTSC; the short line every other frame) or 21281370 / 425568 (PAL); audio
  through common/stereo_resampler.h (windowed sinc, 2x16 taps, 256 phases,
  cutoff 0.45 x the lower rate) 32040 -> 48000 with the session's rate scale;
  pad inputs in JOY1 bit order (B Y Select Start Up Down Left Right A X L R;
  L/R also take L2/R2), opposite directions cancel; states "SNES" v1 + CRC-32
  of the ROM; regions "wram" (mapped $7E0000) and "sram" (persistent .srm
  when the header's chipset says battery: 2, 5, 6); read patches with the
  $80-bank mirror; option "region" (auto/NTSC/PAL, next load). Cartridges
  needing a coprocessor are refused with the chip's name (M20+).
- Frontend: RetroAchievements console 3 with its address map (WRAM at 0,
  cartridge RAM at $020000; Achievements::doFrame), libretro DAT/thumbnails
  "Nintendo - Super Nintendo Entertainment System", cheats: Pro Action Replay
  (AAAAAAVV; RAM write in WRAM, else a read patch) and raw 24-bit; the SNES
  Game Genie "XXXX-XXXX" (after M18: Mesen2's decoder, read from its source,
  and bsnes' bit table agree on every one of 10000 random codes).
- Tests needing ROMs: peterlemon/ppu/ holds PeterLemon's PPU demos (his SNES
  repository, folder PPU) and Games/MonsterFarmJump; not redistributed.
- undisbeliever's snes-test-roms: built with bass-untech (its git submodule,
  cloned with the user's go-ahead). All 71 non-glitch ROMs run and were looked
  at against their descriptions; 21 are ctest checks (snes_ud_*, folder
  undisbeliever/): object-dropout (32 sprites, 34 slivers, X=256 counting
  towards both), vram-mid-scanline (white: writes outside vblank ignored),
  window logic, HDMA to CGRAM, and all 15 vmain-* ROMs, which must and do draw
  identical pictures with and without VMAIN remapping. The hardware-glitch-
  tests (INIDISP/SETINI early read, DMA/HDMA chip-revision crashes) are not
  emulated and not run.

## SNES: the 65C816 (M14, snes/core/w65816.*)
- One class, `W65816`, for the 5A22's CPU now and the SA-1 later. It talks to
  a `W65816::Bus` (virtual read/write/idle; ~300 M cycles/s in a release
  build, ~110x what the SNES needs). Each call is one cycle: read/write for
  cycles with VDA or VPA, idle() for internal ones; read() says which kind
  (Opcode = VDA+VPA, Program = VPA, Data = VDA, Vector = VDA+VPB). The 5A22
  bus (M15) will charge accesses 6/8/12 master clocks by address and idle
  cycles 6.
- Verified against Tom Harte's SingleStepTests (github.com/SingleStepTests/
  65816, MIT; 2.6 GB of JSON, not in the repository: clone it into
  snes/tests/data/65816 or point NUKORA_65816_TESTS_DIR at its v1/ folder).
  w65816_test compares registers, memory and every cycle: for bus cycles the
  address, value, read/write and kind; internal cycles must be idle (their
  address is not compared: the SNES does not see them). 12 s for all 5.08 M
  tests. M15: 264 tests are skipped, (d,x) in emulation mode with DL != 0
  and the pointer at $xxFF: the suite reads the pointer's high byte from the
  next page; hardware stays in the page (gilyon's cputest, verified on
  hardware, checks it as test $27; with the suite's behaviour it fails).
  Passed 100% after three fixes (WAI state leaking between tests in
  the runner; WDM's 2nd cycle is internal; the (a,x) pointer reads of JMP/JSR
  are data, not program, reads).
- Conventions the tests settled: emulation mode keeps P's bits 4-5 set
  (PLP/RTI/REP: |0x30) and S in page 1 (initial states may have another high
  byte: normalize()); PHP/BRK push P as is (bit 4 = B = 1), IRQ/NMI push
  it with bit 4 clear; emulation-mode read-modify-write's extra cycle is a
  write without VDA (internal: idle here, no bus write on the SNES); the
  65816's own stack instructions (PEA, PEI, PER, PHD, PLD, PLB, JSL, RTL,
  JSR (a,x)) use all of S and then put it back in page 1; the 6502's
  instructions wrap direct page within the page in emulation mode only when
  DL = 0, and [d]/PEI never do; one MVN/MVP test is the whole move (the CPU
  does one byte per step and re-executes, 7 cycles a byte).
- Interrupts: every cycle samples NMI-pending/IRQ-and-not-I; an interrupt is
  taken after an instruction when it was pending at that instruction's last
  cycle (so CLI delays one instruction). NMI is a latched edge (nmi()), IRQ a
  level (set_irq()). WAI ends on either line, even IRQ with I set (then no
  interrupt, execution continues). STP until reset(). Hardware interrupts:
  a dummy opcode read + an internal cycle, then pushes (PBR in native mode),
  vectors read as Vector cycles in bank 0, PBR = 0, D cleared. The exact
  5A22 timing of NMI/IRQ against the PPU is M15's job.

## SNES: the 5A22 system (M15: snes/core/cpu.*, ppu.*, cartridge.*, snes.*)
- `Snes` joins Cartridge, Ppu, Cpu (the 5A22) and 128 KiB WRAM; `read_a`/
  `write_a` is the A bus (24-bit), `read_b`/`write_b` the B bus ($21xx).
  `run_frame()` runs until V wraps to 0. No Console adapter yet (M18).
- Cartridge: header scored at $7FB0/$FFB0/$40FFB0 (bsnes' weights: the
  reset vector's first opcode, checksum pair, map mode); copier header
  dropped (size % 1024 == 512); LoROM (ROM also in $40-$6F lower halves,
  SRAM $70-$7D:0000-7FFF), HiROM (SRAM $20-$3F/$A0-$BF:6000-7FFF), ExHiROM;
  non-power-of-two ROMs mirrored like the boards; region from the country
  code (2-12 PAL); FastROM bit; chipset byte kept (coprocessors: M20+).
- Cpu (5A22) is the W65816's Bus. Access speed per bsnes' formula (ROM 8,
  6 in $80+ banks with MEMSEL; $4000-$41FF 12; $2000-$3FFF/$4200-$5FFF 6;
  internal 6). Reads see the bus 4 clocks before the end of their cycle,
  writes land at its end. Time in master clocks; events within a line are
  handled when step() passes them (next_event_h()), so a cycle is a few
  additions: NMI flag at H=2 of line vdisp (225/240; cleared at line 0),
  V IRQ at H=10 of VTIME, H IRQ at HTIME*4+10 (edge, once), HDMA init at
  V=0 H=12, HDMA at H=1104 of visible lines, DRAM refresh at H=538 (40
  clocks), auto-joypad from H=130 of line vdisp (33 steps of 128 clocks;
  busy 4224), line 1364 (1360 NTSC non-interlace odd field line 240; 1368
  PAL interlace odd field line 311), 262/312 lines (+1 interlace even field).
  Measured: NMI handler at V=225 H=88, V IRQ at H=92, H IRQ(200) at H=886
  (event + the instruction in progress + ~62 clocks of interrupt sequence).
- DMA/HDMA: flagged transfers start after the next CPU cycle, on the 8-clock
  grid; DMA 8 + 8/channel + 8/byte; HDMA 18 overhead (anomie; unverified) +
  8 per active channel per line (its table read) + 8/byte (+16 indirect
  reload; an ending indirect channel reads one byte, none if no later channel
  is active); HDMA preempts DMA between bytes and cancels DMA on its channel;
  the CPU resyncs to its cycle length after. A bus cannot reach $2100-$21FF,
  $4000-$41FF, $4200-$421F, $4300-$437F; WRAM<->$2180 does nothing.
  HDMAEN set mid-frame runs uninitialised channels (as hardware: games set
  it in vblank; the first test did not and wrote garbage).
- Multiply/divide: bsnes' per-cycle algorithm (8 / 16 steps, readable
  part-way; a write while busy is ignored). Joypads: 16-bit shift registers,
  1s after 16 reads; auto-read clears JOYn then shifts a bit per 256 clocks.
- PPU (registers only; rendering M18): VRAM/CGRAM/OAM ports with VMAIN
  remapping and increments, the VRAM read prefetch (refilled from the
  address BEFORE it increments: a block read needs one dummy read; nesdev
  wiki; bsnes and Mesen agree), VRAM writes lost outside vblank/forced blank,
  OAM low-table word latch, CGRAM byte latch, BGnHOFS/VOFS and Mode 7 shared
  latches, M7 multiplier ($2134-6), counter latch ($2137 or WRIO bit 7
  falling), OPHCT/OPVCT flip-flops, STAT77/78 (versions 1/3, PAL bit), PPU1/
  PPU2 open bus. All writes kept in regs_ for the renderer.
- APU: four ports that echo what the CPU writes (initially $AA $BB), enough
  for the boot ROM upload loop; M16 replaces them.
- Test ROMs (snes/tests/roms/, not in the zip): cputest/cputest-{basic,
  full}.sfc (gilyon, MIT; built from source with cc65: `make` in
  snes-tests/cputest) and peterlemon/CPU*.sfc (PeterLemon/SNES CPUTest/CPU).
  snes_text_runner reads the BG tilemap as ASCII from VRAM (both suites print
  that way), presses A when asked, --run-all judges the last screen.
- Speed: ~1270 frames/s headless for CPU + timing (21x real time).

## SNES: the SPC700 and the S-SMP (M16: snes/core/spc700.*, apu.*)
- Spc700: one Bus call per cycle (read/write/idle), dummy reads at their real
  addresses (the byte after the opcode; destinations read before written;
  TSET1/TCLR1 read twice) because S-SMP reads can have effects (counters
  clear). SingleStepTests' spc700 (MIT, 81 MB, snes/tests/data/spc700 or
  NUKORA_SPC700_TESTS_DIR): 256,000/256,000 on the first run, every cycle's
  kind/address/value. DIV's overflow behaviour and DAA/DAS as bsnes.
  SLEEP/STOP halt (two cycles per step, as the suite lists).
- Apu: 64 KiB RAM (writes to $F0-$FF land in RAM too, if TEST bit 1), the
  64-byte boot ROM at $FFC0 (CONTROL bit 7; verified by uploading through
  the real protocol in snes_apu_test and by spctest), $F0-$FF: TEST (only
  with P clear; wait states {24,48,120,240} crystal clocks per cycle,
  external for RAM, internal for I/O/ROM/idle; the timers slow less:
  {1,2,4,8}), CONTROL (timer enables: 0->1 resets the counts; bits 4/5 clear
  the input ports 0-1/2-3), DSPADDR/DSPDATA (M16: a register array; M17
  the DSP), ports, $F8-$F9, timer targets (0 = 256), counters (4-bit,
  cleared by reading). Timers: stage 1 toggles every 64 (T0/T1) or 8 (T2)
  cycle ticks, stage 2 counts its falling edges gated by TEST (bit 3 on,
  bit 0 off): 8 kHz and 64 kHz.
- Clock: 24.60672 MHz (32040 Hz x 768, bsnes' measured figure; nominal
  24.576), 24 crystal clocks per cycle. Ticks: master clocks x
  ticks_per_master == APU clocks x ticks_per_apu (NTSC master exactly
  236250000/11 Hz, PAL 21281370 Hz; reduced by their gcd), rebased when
  large. 10 frames: CPU 0.166392 s, APU 0.166393 s.
- The two CPUs: the APU runs behind and catch_up(cpu_clock) runs it to the
  CPU's time when the CPU reads a port and at every line end (Cpu::end_of_line
  -> Snes::line_end). CPU port writes are queued with their tick time; the
  APU sees one once it reads at or after that time, so it may lag freely.
  APU port writes are queued likewise and a CPU read at time T sees those
  up to T. Remaining approximation: whole SPC700 instructions, so a CPU write
  landing inside the instruction that overshoots a catch-up is seen at the
  APU's next read of the port (documented in apu.h).
- spctest needs spcasm: cargo's spcasm 2.0.0 needs nightly; built here with
  RUSTC_BOOTSTRAP=1, RUSTFLAGS="--cap-lints warn", rust-toolchain.toml
  removed and three `?` in src/common.rs given `.map_err(|e| *e)`.
- Speed: CPU + APU ~840 frames/s headless (14x real time).

## SNES: the S-DSP (M17: snes/core/dsp.*)
- One step() per SPC700 cycle time (24 crystal clocks, Apu::tick), 32 steps a
  sample: 32040 Hz. Each step runs the stages the chip runs then: voices
  staggered through V1-V9 (V1 directory address / SRCN, V2 directory entry,
  ADSR1, pitch low, V3 pitch high / BRR header and byte / pitch modulation,
  key-on start-up, interpolation, noise, envelope, V4 BRR decode and pitch
  step and left output, V5 right output and ENDX, V6-V9 the OUTX/ENVX/ENDX
  write-backs), echo in steps 22-30, the per-sample globals in 27-30. The
  schedule and stage contents follow blargg's research (SPC_DSP notes,
  spc_dsp6); the code is Nukora's own (not snes_spc's, which is LGPL).
- Gaussian table: the DSP ROM's 512 entries, diffed against Mesen2's copy
  (identical). Rate counter: 30720-step down-counter with the 32 periods and
  offsets; envelope, noise share it.
- Register writes: ENVX/OUTX writes set the stage buffers (the voice's next
  write-back stores what was written), KON goes to new_kon (taken every
  other sample, cleared 63 clocks after), any ENDX write clears it.
- Bug found by spc_dsp6 ("Misc/noise rates" hung): the noise LFSR advanced
  when the rate counter did NOT fire. blargg's ROMs print "PASSED TESTS" at
  the end and "Failed nn" (+ data) on a failure: checked by breaking ENDX on
  purpose (caught: "Failed 02"). The runner's --fail must be "Failed".
- spc_dsp6 takes 8852 frames (~14 s in Release); spc_smp 2176 frames
  (exhaustive tests); the runner reads the console in scroll order and can
  print a transcript (--transcript) of every line shown.
- Output: Dsp::output() collects left/right pairs; Snes::run_frame() clears it
  first, so Snes::audio() is that frame's sound (~533 pairs at 60 Hz);
  Snes::sample_rate() 32040. The Console adapter resamples it (M18).
- .spc: Apu::load_spc (RAM, the 64 bytes under the boot ROM, DSP registers,
  SPC700 registers, $F1/$F2/$FA-$FF/$F4-$F7 from RAM, echo area cleared).
  snes_spc_play file.spc|rom.sfc [seconds] [out.wav]. PeterLemon's SPC700
  demos (SNES/SPC700/*.spc and their ROMs) play; low peaks in FFVIIPrelude
  are its own volumes (voices 25/127, master 63).
- A bit-exact comparison against blargg's snes_spc (from game-music-emu)
  was blocked by the sandbox's safety check; not attempted another way.
- Speed: CPU + APU + DSP ~620 frames/s headless (~10x real time).
- The user heard "popping" in the WAVs. Measured (every sample step against
  the DSP's register writes): the pitch-modulation demo re-keys a voice at
  full volume at 1.72 s (KON drops its envelope to 0 at once: as on hardware);
  Axel F's sharp steps around 14 s are its sawtooth lead, no register write
  near them; and both files ended mid-wave. snes_spc_play now fades the last
  20 ms. BRR decode re-checked against the reference description.
