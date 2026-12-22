// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <deque>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "common/core_registry.h"
#include "frontend/audio_output.h"
#include "frontend/emu_thread.h"
#include "frontend/input_map.h"
#include "frontend/platform.h"
#include "frontend/qt/pointer_refresh.h"
#include "frontend/session.h"
#include "frontend/qt/race.h"

namespace emu::frontend {

class SdlGamepads;
class Library;
class Achievements;
class Race;

// The Qt shell's link to the emulator: a threaded Session, the input mapper,
// and SDL's gamepads, polled on a timer. QML sees properties and commands;
// the EmulatorView takes the newest frame from here. Lives on the GUI thread.
class Backend : public QObject {
  Q_OBJECT
  friend class Race;
  QML_ELEMENT
  QML_UNCREATABLE("Created by main()")
  Q_PROPERTY(bool hasGame READ hasGame NOTIFY gameChanged)
  Q_PROPERTY(QString gameName READ gameName NOTIFY gameChanged)
  Q_PROPERTY(QString systemName READ systemName NOTIFY gameChanged)
  Q_PROPERTY(QString systemId READ systemId NOTIFY gameChanged)  // "nes", ... ("" with no game)
  Q_PROPERTY(QStringList nameFilters READ nameFilters CONSTANT)
  Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
  Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
  Q_PROPERTY(bool fastForward READ fastForward NOTIFY fastForwardChanged)
  Q_PROPERTY(int slot READ slot WRITE setSlot NOTIFY slotChanged)
  Q_PROPERTY(double fps READ fps NOTIFY fpsChanged)
  // Input recordings (speedrun groundwork): 0 none, 1 recording, 2 replaying.
  Q_PROPERTY(int movieMode READ movieMode NOTIFY movieChanged)
  Q_PROPERTY(QString movieLength READ movieLength NOTIFY runTimeChanged)  // a replay's length ("3:00.000"); "" otherwise
  Q_PROPERTY(QUrl recordingsFolder READ recordingsFolder NOTIFY gameChanged)
  Q_PROPERTY(emu::frontend::Race* race READ race CONSTANT)  // races (race.h)
  // The buttons the first player holds as the console sees them: bit n is
  // Role n (a replay's too), and the roles its controller has.
  Q_PROPERTY(int shownButtons READ shownButtons NOTIFY shownButtonsChanged)
  Q_PROPERTY(int shownRoles READ shownRoles NOTIFY gameChanged)
  // The run's timer: emulated time since the game was loaded (or the
  // recording or replay began), counted in frames, so lag frames count too.
  Q_PROPERTY(QString runTime READ runTime NOTIFY runTimeChanged)
  Q_PROPERTY(bool audioAvailable READ audioAvailable NOTIFY gameChanged)
  Q_PROPERTY(QString gameHash READ gameHash NOTIFY gameChanged)
  Q_PROPERTY(bool handheld READ handheld NOTIFY gameChanged)  // the running console has a screen of its own (no TV)
  Q_PROPERTY(double pixelAspect READ pixelAspect NOTIFY gameChanged)
  Q_PROPERTY(QString gamePath READ gamePath NOTIFY gameChanged)
  Q_PROPERTY(int activeCheats READ activeCheats NOTIFY cheatsApplied)
  Q_PROPERTY(int volume READ volume WRITE setVolume NOTIFY volumeChanged)
  // NES: draw every sprite (no 8-per-line limit, so less flicker). Off by default.
  Q_PROPERTY(bool noSpriteLimit READ noSpriteLimit WRITE setNoSpriteLimit NOTIFY noSpriteLimitChanged)
  // Game Boy: the palette (0 green, 1 grey, 2 Pocket), LCD ghosting
  // (0 off, 1 simple, 2 realistic), and
  // running dmg_boot.bin / cgb_boot.bin from the firmware folder (takes
  // effect at the next game; gbBootRomFound(name) says whether the file is
  // there). Game Boy Color: colour correction (on by default) and colourising
  // original games through cgb_boot.bin (off by default; next game).
  Q_PROPERTY(int gbPalette READ gbPalette WRITE setGbPalette NOTIFY gbPaletteChanged)
  Q_PROPERTY(int gbGhosting READ gbGhosting WRITE setGbGhosting NOTIFY gbGhostingChanged)
  Q_PROPERTY(bool gbBootRom READ gbBootRom WRITE setGbBootRom NOTIFY gbBootRomChanged)
  Q_PROPERTY(bool gbColorCorrection READ gbColorCorrection WRITE setGbColorCorrection NOTIFY gbColorCorrectionChanged)
  Q_PROPERTY(bool gbColorize READ gbColorize WRITE setGbColorize NOTIFY gbColorizeChanged)
  // Super Game Boy, for games made for it (0 off, 1 the first, 2 the second),
  // and whether Color games that support both use it too. Next game.
  Q_PROPERTY(int gbSuper READ gbSuper WRITE setGbSuper NOTIFY gbSuperChanged)
  Q_PROPERTY(bool gbSuperDual READ gbSuperDual WRITE setGbSuperDual NOTIFY gbSuperDualChanged)
  // The cartridge's own program (the player's sgb1.rom / sgb2.rom and boot ROM,
  // when gbSuperFound(model)) instead of Nukora's version; and then every
  // Game Boy game in it, not only those made for it. Next game.
  Q_PROPERTY(bool gbSuperProgram READ gbSuperProgram WRITE setGbSuperProgram NOTIFY gbSuperProgramChanged)
  Q_PROPERTY(bool gbSuperAll READ gbSuperAll WRITE setGbSuperAll NOTIFY gbSuperAllChanged)
  // Game Boy sound: clean (default) or with the hardware's clicks.
  Q_PROPERTY(bool gbHardwareClicks READ gbHardwareClicks WRITE setGbHardwareClicks NOTIFY gbHardwareClicksChanged)
  // F12 saves the picture at the size the screen shows it (scaling, TV shape
  // and smoothing as shown) instead of the console's own size. On by default.
  Q_PROPERTY(bool screenshotsAsShown READ screenshotsAsShown WRITE setScreenshotsAsShown NOTIFY screenshotsAsShownChanged)
  // Remapping. bindingsRevision changes with every change of the table (for QML bindings).
  Q_PROPERTY(int bindingsRevision READ bindingsRevision NOTIFY bindingsChanged)
  Q_PROPERTY(int captureRole READ captureRole NOTIFY captureChanged)   // -1: not capturing
  Q_PROPERTY(bool capturePad READ capturePad NOTIFY captureChanged)
  // Gamepads drive the interface (uiPad, below), not the game: whenever the
  // game's picture does not have the focus. Main.qml keeps this.
  Q_PROPERTY(bool uiMode READ uiMode WRITE setUiMode NOTIFY uiModeChanged)

 public:
  struct Options {
    std::string data_dir;  // empty = beside the game (with organized: saves/, states/... in it)
    bool organized = false;
    bool import_beside_game = false;
    bool mute = false;
    bool pace = true;      // tests turn this off
    std::vector<std::pair<std::string, int>> core_options;
    qint64 snapshot_after_ms = 120'000;    // see kSnapshotAfterMs (tests shorten these)
    qint64 snapshot_on_close_ms = 30'000;
  };
  static constexpr int kSlots = 4;
  static constexpr int kPollMs = 2;  // input, frames and upkeep
  // Play time is written every kSessionWriteMs; a snapshot is taken once
  // snapshot_after_ms of play is reached, and again on leaving a game played
  // at least snapshot_on_close_ms.
  static constexpr qint64 kSessionWriteMs = 30'000;
  // (The two snapshot times are Options, defaulting to 2 min and 30 s.)

  // `pads` may be null (no gamepads).
  Backend(AudioOutput& audio, const CoreRegistry& registry, Options options, SdlGamepads* pads = nullptr,
          QObject* parent = nullptr);
  ~Backend() override;

  bool hasGame() const { return session_.has_game(); }
  QString gameName() const { return QString::fromStdString(session_.game_name()); }
  QString systemName() const;
  QString systemId() const;
  QStringList nameFilters() const { return name_filters_; }
  bool paused() const { return session_.paused(); }
  void setPaused(bool paused);
  bool muted() const { return session_.muted(); }
  void setMuted(bool muted);
  bool fastForward() const { return session_.fast_forward(); }
  int slot() const { return slot_; }
  void setSlot(int slot);
  double fps() const { return fps_; }
  int movieMode() const { return movie_mode_; }
  Race* race() const { return race_; }
  int shownButtons() const { return shown_buttons_; }
  int shownRoles() const;
  // Roles (bit n is Role n) as the gamepad buttons (bit n is PadButton n) that
  // do them: the player's mapping, or the usual one while a run is watched.
  Q_INVOKABLE int padPlaces(int roles) const;
  Q_INVOKABLE int padButton(const QString& id) const;  // "South"; -1 if there is none
  QString runTime() const { return run_time_; }
  QString movieLength() const { return movie_length_; }
  QUrl recordingsFolder() const;
  bool audioAvailable() const { return session_.audio_available(); }
  QString gameHash() const { return game_hash_; }
  QString gamePath() const { return QString::fromStdString(session_.game_path()); }
  int activeCheats() const { return active_cheats_; }
  emu::Screen screen() const;  // what the running console was played on
  bool handheld() const { return screen() != emu::Screen::Tv; }
  QColor panelColor() const;   // the first Game Boys' LCD without a picture
  double pixelAspect() const;  // the running console's TV pixel shape; 1 without a game
  int volume() const { return session_.volume(); }
  void setVolume(int percent);
  bool noSpriteLimit() const { return session_.core_option("sprite_limit", 0) == 1; }
  void setNoSpriteLimit(bool on);
  int gbPalette() const { return session_.core_option("palette", 0); }
  void setGbPalette(int choice);
  int gbGhosting() const { return session_.core_option("lcd_ghosting", 0); }
  void setGbGhosting(int mode);
  bool gbBootRom() const { return session_.core_option("boot_rom", 0) == 1; }
  void setGbBootRom(bool on);
  Q_INVOKABLE bool gbBootRomFound(const QString& name = QStringLiteral("dmg_boot.bin")) const;
  bool gbColorCorrection() const { return session_.core_option("color_correction", 1) == 1; }
  void setGbColorCorrection(bool on);
  bool gbColorize() const { return session_.core_option("colorize", 0) == 1; }
  void setGbColorize(bool on);
  int gbSuper() const { return session_.core_option("super_game_boy", 0); }
  void setGbSuper(int choice);
  bool gbSuperDual() const { return session_.core_option("super_dual", 0) == 1; }
  bool gbSuperProgram() const { return session_.core_option("super_program", 0) != 0; }
  void setGbSuperProgram(bool on);
  bool gbSuperAll() const { return session_.core_option("super_all", 0) == 1; }
  void setGbSuperAll(bool on);
  Q_INVOKABLE bool gbSuperFound(int model) const;
  void setGbSuperDual(bool on);
  bool gbHardwareClicks() const { return session_.core_option("sound", 0) == 1; }
  void setGbHardwareClicks(bool on);
  bool screenshotsAsShown() const { return screenshots_as_shown_; }
  void setScreenshotsAsShown(bool on);
  // The game picture's size on screen in device pixels, and its filtering
  // (EmulatorView reports both whenever they change), for screenshotsAsShown.
  void setShownPicture(QSize device_pixels, bool smooth);
  // Optional: play time, snapshots and opened games go to this library.
  void setLibrary(Library* library);
  // Optional: RetroAchievements for the games played. Set before the first game.
  void setAchievements(Achievements* achievements);
  qint64 playedMs() const { return played_ms_; }  // in the current session

  Q_INVOKABLE bool openUrl(const QUrl& url);
  Q_INVOKABLE bool openFile(const QString& path);
  // Back to the library: play time and a snapshot recorded, saves written.
  Q_INVOKABLE void closeGame();
  Q_INVOKABLE void restartGame();  // loads the game again (mods take effect)

  // Cheats: "" if the running console understands `code`, else why not.
  Q_INVOKABLE QString checkCheat(const QString& code) const;
  // The running game's enabled cheats from the library, applied now.
  Q_INVOKABLE void applyCheats();
  Q_INVOKABLE void reset();
  Q_INVOKABLE void saveState() { session_.save_state(slot_); }
  Q_INVOKABLE void loadState();
  Q_INVOKABLE void screenshot() { session_.screenshot(); }
  Q_INVOKABLE void recordMovie();               // from power-on, to the next free file in recordingsFolder
  Q_INVOKABLE void playMovie(const QUrl& file);  // the game must be the recording's
  Q_INVOKABLE void stopMovie();
  // The window lost the focus (or got it back): no key stays held, and pads
  // are ignored while another program is in front.
  Q_INVOKABLE void setWindowActive(bool active);

  // ---- remapping ----
  int bindingsRevision() const { return bindings_revision_; }
  int captureRole() const { return capture_role_; }
  bool capturePad() const { return capture_pad_; }
  // The button roles a binding table has, as [{role: int, label: "Up"}...].
  Q_INVOKABLE QVariantList bindableRoles() const;
  Q_INVOKABLE QString keysText(int role) const;     // "Up, W"; "" if none
  Q_INVOKABLE QString buttonsText(int role) const;  // "D-pad Up"
  Q_INVOKABLE QString buttonsShortText(int role) const;  // "D-pad ↑", "South"
  // Whether no game control uses this key (races use Space then).
  Q_INVOKABLE bool keyUnused(const QString& id) const;
  Q_INVOKABLE QString bindingsText() const;         // Bindings::to_text(), for the settings file
  Q_INVOKABLE void setBindingsText(const QString& text);
  Q_INVOKABLE void resetBindings();
  Q_INVOKABLE void clearBinding(int role, bool pad);
  // The next key pressed (pad: gamepad button) is added to the role, and taken
  // from any other role. Esc cancels. Nukora's own keys (F5, P...) are refused.
  Q_INVOKABLE void startCapture(int role, bool pad);
  Q_INVOKABLE void cancelCapture();
  void setBindings(const Bindings& b);
  bool uiMode() const { return ui_mode_; }
  void setUiMode(bool on);
  // A gamepad event (from SdlGamepads, or a test).
  void padEvent(const Event& e);
  const Bindings& bindings() const { return input_.bindings(); }

  // From the EmulatorView, which has the keyboard focus.
  void key(Key k, bool down);
  // From the EmulatorView, once it is in a window: the window's refreshes
  // drive the emulation (display sync) when its frames are vsync-throttled.
  void attachWindow(QQuickWindow* window);
  bool displaySync() const { return sync_on_; }
  // For tests: a present at `now_ns` on a screen of `refresh_hz`, as the
  // render thread reports it (with the software renderer's veto lifted).
  void testSwap(u64 now_ns, double refresh_hz) {
    test_swaps_ = true;  // from now on the real presents are ignored
    sync_allowed_ = true;
    refresh_hz_ = refresh_hz;
    swapped(now_ns);
  }

  // The newest frame (empty before the first one); GUI thread, or the render
  // thread while the GUI thread is blocked in a scene-graph sync.
  const FrameCopy& frame() const { return frame_; }
  Session& session() { return session_; }
  const InputMapper& input() const { return input_; }

 signals:
  void gameChanged();
  void pausedChanged();
  void mutedChanged();
  void volumeChanged();
  void noSpriteLimitChanged();
  void gbPaletteChanged();
  void gbGhostingChanged();
  void gbBootRomChanged();
  void gbColorCorrectionChanged();
  void gbColorizeChanged();
  void gbSuperChanged();
  void gbSuperDualChanged();
  void gbSuperProgramChanged();
  void gbSuperAllChanged();
  void gbHardwareClicksChanged();
  void screenshotsAsShownChanged();
  void fastForwardChanged();
  void slotChanged();
  void fpsChanged();
  void movieChanged();
  void shownButtonsChanged();
  void runTimeChanged();
  void frameReady();
  void renderWanted();  // display sync: keep the window refreshing
  void bindingsChanged();
  void cheatsApplied();
  void captureChanged();
  void uiModeChanged();
  void uiPad(int button, bool down);  // a PadButton while uiMode is on (UiNavigator's)
  void menuWanted();  // in a game: the guide button, or both sticks pressed
  void message(const QString& text);  // status: "State saved (slot 1)"
  void error(const QString& text);    // needs the user's attention: "Cannot load ..."

 private:
  void poll();
  bool eventFilter(QObject* watched, QEvent* event) override;
  void endCapture();
  void bindCaptured(Key k, PadButton b);
  void pullFrame();
  void onFrameSwapped();  // the render thread
  void swapped(u64 now_ns);
  void updateRunning();
  void endPlay();        // records the current game's session
  void takeSnapshot();
  void setFastForward(bool on);
  void post(void (Backend::*signal)(const QString&), const std::string& text);

  void update_screenshot_size();

  Session session_;
  bool screenshots_as_shown_ = true;
  QSize shown_size_;
  bool shown_smooth_ = false;
  SdlGamepads* pads_;
  InputMapper input_;
  QTimer timer_;
  QStringList name_filters_;
  std::deque<Event> pad_events_;
  FrameCopy frame_;
  bool window_active_ = true;
  int slot_ = 1;
  double fps_ = 0;
  int movie_mode_ = 0;
  int shown_buttons_ = 0;
  const CoreRegistry& registry_;
  Race* race_ = nullptr;  // (a child)
  QString run_time_, movie_length_;
  void updateMovie();  // (from poll)
  u64 fps_serial_ = 0;
  qint64 fps_since_ms_ = 0;

  // Remapping (GUI thread).
  int bindings_revision_ = 0;
  int capture_role_ = -1;
  bool capture_pad_ = false;
  bool ui_mode_ = false;
  bool left_click_ = false, right_click_ = false;  // the sticks, for menuWanted

  // Play tracking (GUI thread).
  QPointer<Library> library_;
  QPointer<Achievements> achievements_;
  qint64 last_idle_ms_ = 0;
  qint64 snapshot_after_ms_, snapshot_on_close_ms_;
  QString game_hash_;
  qint64 session_id_ = 0;
  qint64 played_ms_ = 0, written_ms_ = 0;
  qint64 last_poll_ms_ = 0;
  bool snapshot_taken_ = false;
  int active_cheats_ = 0;

  // Display sync. Written on the GUI thread, read on the render thread:
  QPointer<QQuickWindow> window_;
  std::unique_ptr<PointerRefresh> pointer_refresh_;
  std::atomic<double> refresh_hz_{0};
  std::atomic<double> core_hz_{0};
  std::atomic<bool> sync_allowed_{false};  // not the software renderer
  std::atomic<bool> running_{false};       // a game, not paused
  std::atomic<bool> test_swaps_{false};
  // The render thread's own (sync_on_ is read elsewhere only for display):
  std::atomic<bool> sync_on_{false};
  bool sync_failed_ = false;  // presents came faster than the refresh: no vsync, never again
  u64 last_swap_ns_ = 0;
  double swap_interval_ = 0;  // seconds, smoothed
  int swap_samples_ = 0;
  double carry_ = 0;
  QTimer stall_timer_;
  QElapsedTimer stall_clock_;
};

}  // namespace emu::frontend
