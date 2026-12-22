// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QStringList>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

#include "frontend/movie.h"
#include "frontend/qt/livesplit.h"

namespace emu::frontend {

class Backend;

// Races for the interface (the rules: frontend/race.h): a countdown, splits,
// the finish, the runs kept, checking and watching a run. Backend owns it.
//
// The parts of a game are the runner's (their names; the last one's end is
// the finish). Without names, split() marks parts as they come and finish()
// ends the run. The comparison is the runner's best run of the same game
// file, read from the runs themselves: there is no other record of it.
class Race : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Backend.race")
  Q_PROPERTY(State state READ state NOTIFY stateChanged)
  Q_PROPERTY(int count READ count NOTIFY countChanged)  // the countdown: 3, 2, 1
  // The countdown waits while this is on (a menu or a dialog is over the game).
  Q_PROPERTY(bool waiting READ waiting WRITE setWaiting NOTIFY waitingChanged)
  Q_PROPERTY(emu::frontend::LiveSplit* liveSplit READ liveSplit CONSTANT)
  // The parts, the finish last: [{name, time, delta, ahead, done, current, best}]
  // (time: when it ended, "" if not yet; best: the best run's time there).
  Q_PROPERTY(QVariantList parts READ parts NOTIFY partsChanged)
  Q_PROPERTY(QString realTime READ realTime NOTIFY ticked)
  Q_PROPERTY(int pauses READ pauses NOTIFY ticked)
  Q_PROPERTY(QString lateBy READ lateBy NOTIFY ticked)  // past the best run's time for this part: "+1.2"
  Q_PROPERTY(bool named READ named NOTIFY partsChanged)
  Q_PROPERTY(QVariantMap result READ result NOTIFY resultChanged)
  Q_PROPERTY(bool checking READ checking NOTIFY checkChanged)
  Q_PROPERTY(double checkProgress READ checkProgress NOTIFY checkChanged)
  Q_PROPERTY(QVariantMap checkResult READ checkResult NOTIFY checkChanged)

 public:
  enum State { Idle, Countdown, Running, Finished, Watching, Watched };
  Q_ENUM(State)

  explicit Race(Backend& backend);
  ~Race() override;

  State state() const { return state_; }
  bool running() const { return state_ == Countdown || state_ == Running; }
  // The game waits for this, whatever else asks (the countdown, the results).
  bool holding() const { return state_ == Countdown || state_ == Finished || state_ == Watched; }
  bool starting() const { return starting_; }
  int count() const { return count_; }
  bool waiting() const { return waiting_; }
  void setWaiting(bool on);
  LiveSplit* liveSplit() { return &live_; }
  QVariantList parts() const;
  QString realTime() const;
  int pauses() const { return pauses_; }
  QString lateBy() const;
  bool named() const { return !names_.isEmpty(); }
  QVariantMap result() const { return result_; }
  bool checking() const { return cancel_ != nullptr; }
  double checkProgress() const { return check_progress_; }
  QVariantMap checkResult() const { return check_result_; }

  // The runs kept of a game file, newest first: [{url, time, date, runner, best}].
  Q_INVOKABLE QVariantList runs(const QString& game, const QString& system) const;
  // Starts the game (if it is not the one running) and the countdown.
  Q_INVOKABLE bool start(const QString& game, const QStringList& names, const QString& runner);
  Q_INVOKABLE void again();     // from power-on, with the same parts
  Q_INVOKABLE void split();     // this part is over (the last one's end is the finish)
  Q_INVOKABLE void undo();      // takes the last split back
  Q_INVOKABLE void finish();
  Q_INVOKABLE void carryOn();   // it was not the finish: the run goes on
  // Ends whatever is on and leaves the game. A finished run is kept, unless not `keep`.
  Q_INVOKABLE void leave(bool keep = true);
  // Replays a run in the game's window, its splits beside it.
  Q_INVOKABLE bool watch(const QUrl& run, const QString& game);
  // The parts' names in a LiveSplit splits file; empty (and an error shown) if it cannot be read.
  Q_INVOKABLE QStringList partsFromSplits(const QUrl& file);
  // Checks a run in the background: checking, checkProgress, then checkResult
  // {valid, problems, time, runner, real, paused, pauses, parts, date, program, url}.
  Q_INVOKABLE void check(const QUrl& run, const QString& game);
  Q_INVOKABLE void cancelCheck();
  Q_INVOKABLE void clearCheck();

  void setCountdownMs(int ms) { countdown_ms_ = ms; }  // (tests; one step of it)

 signals:
  void stateChanged();
  void countChanged();
  void waitingChanged();
  void partsChanged();
  void ticked();
  void resultChanged();
  void checkChanged();

 private:
  struct Mark {
    QString name;
    u64 frame = 0;
  };
  void set_state(State s);
  void go();
  void tick();
  void game_changed();
  void pause_changed();
  bool read_run(const QString& path, Movie& out, QString& error, bool header_only) const;
  // The best finished run of an image, but `except`; its finish is 0 if there is none.
  Movie::Race best_run(const QString& dir, u32 crc, u64 size, const QString& except = {}) const;
  u64 best_at(size_t part, const QString& name) const;  // frames; 0 if unknown
  QString time_text(u64 frames) const;
  QString delta_text(double seconds) const;
  QVariantMap describe(const Movie& m) const;

  Backend& backend_;
  State state_ = Idle;
  bool starting_ = false, waiting_ = false;
  LiveSplit live_;
  int skipped() const;  // parts the finish leaves out
  int count_ = 0;
  int countdown_ms_ = 1000;
  QTimer countdown_, tick_;
  QString game_, runner_, file_;
  QStringList names_;
  std::vector<Mark> marks_;     // the splits made
  Movie::Race best_, watched_;  // the run compared with; the one watched
  QElapsedTimer clock_;         // since the start
  qint64 real_ms_ = 0, paused_ms_ = 0, paused_since_ = -1;
  int pauses_ = 0;
  QVariantMap result_;
  size_t shown_marks_ = 0;

  QThreadPool pool_;  // one check at a time
  std::shared_ptr<std::atomic<bool>> cancel_;
  double check_progress_ = 0;
  QVariantMap check_result_;
};

}  // namespace emu::frontend
