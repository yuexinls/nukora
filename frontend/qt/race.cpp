// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "frontend/qt/race.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <algorithm>
#include <cmath>

#include "common/patch.h"
#include "frontend/qt/achievements.h"
#include "frontend/qt/backend.h"
#include "frontend/qt/library.h"
#include "frontend/race.h"

namespace emu::frontend {

namespace {

std::vector<u8> read_whole(const QString& path) {
  QFile f(path);
  constexpr qint64 kMost = qint64(512) << 20;
  if (!f.open(QIODevice::ReadOnly) || f.size() > kMost) return {};
  const QByteArray d = f.readAll();
  return {d.begin(), d.end()};
}

QString local_path(const QUrl& url) { return url.isLocalFile() ? url.toLocalFile() : url.toString(); }

}  // namespace

Race::Race(Backend& backend) : QObject(&backend), backend_(backend), live_(this) {
  pool_.setMaxThreadCount(1);
  countdown_.setTimerType(Qt::PreciseTimer);
  connect(&countdown_, &QTimer::timeout, this, [this] {
    if (waiting_) return;
    if (--count_ > 0) emit countChanged();
    else go();
  });
  tick_.setInterval(33);
  connect(&tick_, &QTimer::timeout, this, &Race::tick);
  connect(&backend, &Backend::gameChanged, this, &Race::game_changed);
  connect(&backend, &Backend::pausedChanged, this, &Race::pause_changed);
}

Race::~Race() {
  if (cancel_) *cancel_ = true;
  pool_.waitForDone();
}

void Race::set_state(State s) {
  if (s == state_) return;
  state_ = s;
  if (s == Running || s == Watching) tick_.start();
  else tick_.stop();
  if (s != Countdown) countdown_.stop();
  emit stateChanged();
  emit partsChanged();
  emit ticked();
}

void Race::setWaiting(bool on) {
  if (on == waiting_) return;
  waiting_ = on;
  emit waitingChanged();
}

int Race::skipped() const { return named() ? std::max(0, static_cast<int>(names_.size()) - 1 - static_cast<int>(marks_.size())) : 0; }

QString Race::time_text(u64 frames) const {
  return QString::fromStdString(Movie::format_time(frames, backend_.session().frame_rate()));
}

QString Race::delta_text(double seconds) const {
  const double s = std::abs(seconds);
  const QString sign = seconds < 0 ? QStringLiteral("\u2212") : QStringLiteral("+");
  if (s < 60) return sign + QString::number(s, 'f', 1);
  return sign + QString::number(static_cast<int>(s) / 60) + ':' +
         QStringLiteral("%1").arg(static_cast<int>(s) % 60, 2, 10, QLatin1Char('0'));
}

// ---- the runs kept ---------------------------------------------------------------

bool Race::read_run(const QString& path, Movie& out, QString& error, bool header_only) const {
  const std::vector<u8> file = read_whole(path);
  if (file.empty()) {
    error = QStringLiteral("Cannot open '%1'").arg(QFileInfo(path).fileName());
    return false;
  }
  std::string e;
  if (out.parse(file, e, header_only)) return true;
  error = QStringLiteral("Cannot read '%1': %2").arg(QFileInfo(path).fileName(), QString::fromStdString(e));
  return false;
}

Movie::Race Race::best_run(const QString& dir, u32 crc, u64 size, const QString& except) const {
  Movie::Race best;
  for (const QFileInfo& f : QDir(dir).entryInfoList({"*.nkr"}, QDir::Files)) {
    Movie m;
    QString error;
    if (f.absoluteFilePath() == except || !read_run(f.absoluteFilePath(), m, error, true)) continue;
    if (m.race.rules != kRaceRules || m.race.finish == 0 || m.image_crc != crc || m.image_size != size) continue;
    if (best.finish == 0 || m.race.finish < best.finish) best = m.race;
  }
  return best;
}

QVariantList Race::runs(const QString& game, const QString& system) const {
  const std::vector<u8> image = read_whole(game);
  if (image.empty()) return {};
  const u32 crc = crc32(image.data(), image.size());
  const QDir dir(QString::fromStdString(backend_.session_.races_dir(game.toStdString(), system.toStdString())));
  QVariantList out;
  u64 best = 0;
  int best_row = -1;
  for (const QFileInfo& f : dir.entryInfoList({"*.nkr"}, QDir::Files, QDir::Time)) {
    Movie m;
    QString error;
    if (!read_run(f.absoluteFilePath(), m, error, true)) continue;
    if (m.race.rules <= 0 || m.race.finish == 0 || m.image_crc != crc || m.image_size != image.size()) continue;
    if (m.race.rules == kRaceRules && (best == 0 || m.race.finish < best)) {
      best = m.race.finish;
      best_row = static_cast<int>(out.size());
    }
    QVariantMap row = describe(m);
    row["url"] = QUrl::fromLocalFile(f.absoluteFilePath());
    row["best"] = false;
    out.push_back(row);
  }
  if (best_row >= 0) {
    QVariantMap row = out[best_row].toMap();
    row["best"] = true;
    out[best_row] = row;
  }
  return out;
}

QVariantMap Race::describe(const Movie& m) const {
  auto text = [&](u64 frames) { return QString::fromStdString(Movie::format_time(frames, m.frame_rate)); };
  QVariantList parts;
  for (const auto& [name, frame] : m.race.splits)
    parts.push_back(QVariantMap{{"name", QString::fromStdString(name)}, {"time", text(frame)}});
  return {{"time", text(m.race.finish)},
          {"runner", QString::fromStdString(m.author)},
          {"real", QString::fromStdString(Movie::format_time(m.race.real_ms, 1000))},
          {"paused", QString::fromStdString(Movie::format_time(m.race.paused_ms, 1000))},
          {"pauses", static_cast<int>(m.race.pauses)},
          {"parts", parts},
          {"game", QString::fromStdString(m.game_name)},
          {"program", QString::fromStdString(m.program)},
          {"date", QLocale().toString(QDateTime::fromSecsSinceEpoch(static_cast<qint64>(m.created)).date(), QLocale::ShortFormat)}};
}

// ---- a race ------------------------------------------------------------------------

bool Race::start(const QString& game, const QStringList& names, const QString& runner) {
  starting_ = true;
  Session& s = backend_.session_;
  if (state_ == Finished) s.end_race(true);
  if (state_ != Idle) set_state(Idle);
  bool ok = backend_.hasGame() && backend_.gamePath() == game;
  if (!ok) ok = backend_.openFile(game);
  if (ok) {
    game_ = game;
    runner_ = runner.trimmed();
    names_.clear();
    for (const QString& n : names)
      if (!n.trimmed().isEmpty() && names_.size() <= static_cast<int>(Movie::kMaxSplits)) names_ << n.trimmed();
    const QString dir = QString::fromStdString(s.races_dir(game.toStdString(), backend_.systemId().toStdString()));
    QDir().mkpath(dir);
    const std::vector<u8> image = read_whole(game);
    best_ = best_run(dir, crc32(image.data(), image.size()), image.size());
    const QString stem = QFileInfo(game).completeBaseName();
    for (int n = 1; n < 100000; ++n) {
      file_ = QDir(dir).absoluteFilePath(QStringLiteral("%1_%2.nkr").arg(stem).arg(n, 3, 10, QLatin1Char('0')));
      if (!QFile::exists(file_)) break;
    }
    ok = s.start_race(file_.toStdString(), runner_.toStdString());
  }
  if (!ok) {
    starting_ = false;
    return false;
  }
  if (backend_.achievements_) backend_.achievements_->reset();  // (a power-on)
  backend_.active_cheats_ = 0;
  backend_.frame_ = FrameCopy{};  // (the race's first picture is its own)
  backend_.input_.clear_all();
  marks_.clear();
  result_.clear();
  real_ms_ = paused_ms_ = 0;
  paused_since_ = -1;
  pauses_ = 0;
  count_ = 3;
  live_.ready();
  set_state(Countdown);
  countdown_.start(countdown_ms_);
  starting_ = false;
  backend_.updateMovie();
  backend_.updateRunning();
  emit backend_.cheatsApplied();
  emit backend_.pausedChanged();
  emit backend_.frameReady();
  emit countChanged();
  emit resultChanged();
  return true;
}

void Race::go() {
  count_ = 0;
  emit countChanged();
  set_state(Running);
  clock_.start();
  live_.start();
  backend_.session_.set_paused(false);
  backend_.updateRunning();
  emit backend_.pausedChanged();
}

void Race::again() {
  if (game_.isEmpty()) return;
  const QStringList names = names_;  // (start() rebuilds them)
  start(QString(game_), names, QString(runner_));
}

void Race::split() {
  if (state_ != Running || backend_.paused()) return;
  if (named() && marks_.size() + 1 >= static_cast<size_t>(names_.size())) return finish();
  const u64 frame = backend_.session_.movie_frame();
  if (frame == 0 || (!marks_.empty() && frame <= marks_.back().frame) || marks_.size() >= Movie::kMaxSplits) return;
  const QString name = named() ? names_[static_cast<int>(marks_.size())]
                               : QStringLiteral("Part %1").arg(marks_.size() + 1);
  marks_.push_back({name, frame});
  live_.split(time_text(frame));
  emit partsChanged();
}

void Race::undo() {
  if (state_ != Running || marks_.empty()) return;
  marks_.pop_back();
  live_.undo();
  emit partsChanged();
}

void Race::finish() {
  if (state_ != Running || backend_.session_.movie_frame() == 0) return;
  const bool was_paused = backend_.paused();
  Movie::Race race;
  race.rules = kRaceRules;
  for (const Mark& m : marks_) race.splits.emplace_back(m.name.toStdString(), m.frame);
  real_ms_ = clock_.elapsed();
  qint64 paused = paused_ms_;
  if (was_paused && paused_since_ >= 0) paused += real_ms_ - paused_since_;
  race.real_ms = static_cast<u64>(real_ms_);
  race.paused_ms = static_cast<u64>(paused);
  race.pauses = static_cast<u32>(pauses_);
  const bool saved = backend_.session_.finish_race(race);
  const u64 frames = backend_.session_.movie_frame();
  live_.finish(time_text(frames), skipped());
  const double rate = backend_.session_.frame_rate();
  const bool first = best_.finish == 0;
  result_ = {{"time", time_text(frames)},
             {"real", QString::fromStdString(Movie::format_time(race.real_ms, 1000))},
             {"paused", QString::fromStdString(Movie::format_time(race.paused_ms, 1000))},
             {"pauses", pauses_},
             {"saved", saved},
             {"first", first},
             {"newBest", !first && frames < best_.finish},
             {"best", first ? QString() : time_text(best_.finish)},
             {"delta", first ? QString() : delta_text((static_cast<double>(frames) - static_cast<double>(best_.finish)) / rate)},
             {"file", QFileInfo(file_).fileName()},
             {"folder", QUrl::fromLocalFile(QFileInfo(file_).absolutePath())}};
  if (!was_paused) paused_since_ = real_ms_;  // (should the run go on, the wait was a pause)
  emit resultChanged();
  set_state(Finished);
  backend_.updateRunning();
  emit backend_.pausedChanged();
}

void Race::carryOn() {
  if (state_ != Finished) return;
  if (paused_since_ >= 0) paused_ms_ += clock_.elapsed() - paused_since_;
  paused_since_ = -1;
  ++pauses_;
  live_.unfinish(skipped());
  set_state(Running);
  backend_.session_.set_paused(false);
  backend_.updateRunning();
  emit backend_.pausedChanged();
}

void Race::leave(bool keep) {
  if (state_ == Idle) return;
  const State was = state_;
  if (was == Running) live_.drop();
  set_state(Idle);
  backend_.session_.end_race(was == Finished && keep);
  if (backend_.library_) backend_.closeGame();
  else backend_.openFile(game_);  // (without a library to go back to: the game, as usual)
}

// Another game, or none: whatever was on is over (the session ended it).
void Race::game_changed() {
  if (starting_) return;
  if (state_ == Running) live_.drop();
  set_state(Idle);
}

void Race::pause_changed() {
  if (state_ != Running) return;
  if (backend_.paused()) {
    ++pauses_;
    paused_since_ = clock_.elapsed();
  } else if (paused_since_ >= 0) {
    paused_ms_ += clock_.elapsed() - paused_since_;
    paused_since_ = -1;
  }
  emit ticked();
}

void Race::tick() {
  if (state_ == Watching) {
    const u64 frame = backend_.session_.movie_frame();
    size_t reached = 0;
    while (reached < watched_.splits.size() && watched_.splits[reached].second <= frame) ++reached;
    if (reached != shown_marks_) {
      shown_marks_ = reached;
      emit partsChanged();
    }
    if (backend_.session_.movie_mode() == Session::MovieMode::None) {
      backend_.setPaused(true);
      result_["verdict"] = QString::fromStdString(backend_.session_.movie_result());
      result_["matched"] = backend_.session_.movie_matched();
      emit resultChanged();
      set_state(Watched);
    }
  }
  if (state_ == Running && live_.connected()) live_.time(time_text(backend_.session_.movie_frame()));
  emit ticked();
}

QString Race::realTime() const {
  if (state_ == Idle || state_ == Countdown) return QString::fromStdString(Movie::format_time(0, 1000));
  if (state_ == Watching || state_ == Watched) return result_.value("real").toString();
  return QString::fromStdString(Movie::format_time(static_cast<u64>(state_ == Running ? clock_.elapsed() : real_ms_), 1000));
}

u64 Race::best_at(size_t part, const QString& name) const {
  if (best_.finish == 0) return 0;
  if (part < best_.splits.size() && (!named() || best_.splits[part].first == name.toStdString())) return best_.splits[part].second;
  for (const auto& [n, frame] : best_.splits)
    if (named() && n == name.toStdString()) return frame;
  return 0;
}

QVariantList Race::parts() const {
  QVariantList out;
  if (state_ == Idle) return out;
  const double rate = backend_.session().frame_rate();
  auto row = [&](const QString& name, u64 done_at, u64 best, bool current) {
    const double d = (static_cast<double>(done_at) - static_cast<double>(best)) / rate;
    out.push_back(QVariantMap{{"name", name},
                              {"time", done_at ? time_text(done_at) : QString()},
                              {"best", best ? time_text(best) : QString()},
                              {"delta", done_at && best ? delta_text(d) : QString()},
                              {"ahead", d < 0},
                              {"done", done_at != 0},
                              {"current", current}});
  };
  if (state_ == Watching || state_ == Watched) {
    const size_t reached = state_ == Watched ? watched_.splits.size() : shown_marks_;
    for (size_t i = 0; i < watched_.splits.size(); ++i)
      row(QString::fromStdString(watched_.splits[i].first), i < reached ? watched_.splits[i].second : 0, 0, i == reached && state_ == Watching);
    row(QStringLiteral("Finish"), state_ == Watched ? watched_.finish : 0, 0, reached == watched_.splits.size() && state_ == Watching);
    return out;
  }
  const u64 finish_at = state_ == Finished ? backend_.session().movie_frame() : 0;
  for (size_t i = 0; i < marks_.size(); ++i) row(marks_[i].name, marks_[i].frame, best_at(i, marks_[i].name), false);
  const int ahead = named() ? static_cast<int>(names_.size()) - 1 : 0;
  for (int i = static_cast<int>(marks_.size()); i < ahead; ++i)
    row(names_[i], 0, best_at(static_cast<size_t>(i), names_[i]), i == static_cast<int>(marks_.size()) && state_ == Running);
  row(named() ? names_.last() : QStringLiteral("Finish"), finish_at, best_.finish,
      static_cast<int>(marks_.size()) >= ahead && state_ == Running);
  return out;
}

QString Race::lateBy() const {
  if (state_ != Running || best_.finish == 0) return {};
  const size_t i = marks_.size();
  const bool last = !named() || i + 1 >= static_cast<size_t>(names_.size());
  const u64 best = last ? best_.finish : best_at(i, names_[static_cast<int>(i)]);
  const u64 now = backend_.session().movie_frame();
  if (best == 0 || now <= best) return {};
  return delta_text(static_cast<double>(now - best) / backend_.session().frame_rate());
}

// ---- other people's runs -----------------------------------------------------------

bool Race::watch(const QUrl& run, const QString& game) {
  Movie m;
  QString error;
  if (!read_run(local_path(run), m, error, true)) {
    emit backend_.error(error);
    return false;
  }
  if (m.race.rules <= 0) {
    emit backend_.error(QStringLiteral("This is an ordinary recording, not a race: start its game, then Emulation > Play a recording."));
    return false;
  }
  starting_ = true;
  if (state_ != Idle) set_state(Idle);
  bool ok = (backend_.hasGame() && backend_.gamePath() == game) || backend_.openFile(game);
  if (ok) {
    backend_.playMovie(run);
    ok = backend_.session_.movie_mode() == Session::MovieMode::Playing;
  }
  starting_ = false;
  if (!ok) return false;
  game_ = game;
  names_.clear();
  watched_ = m.race;
  shown_marks_ = 0;
  pauses_ = static_cast<int>(m.race.pauses);
  result_ = describe(m);
  emit resultChanged();
  set_state(Watching);
  backend_.updateRunning();
  emit backend_.pausedChanged();
  return true;
}

QStringList Race::partsFromSplits(const QUrl& file) {
  const std::vector<u8> d = read_whole(local_path(file));
  QString error = QStringLiteral("The file cannot be read");
  QStringList names;
  if (!d.empty()) names = LiveSplit::segments(QByteArray(reinterpret_cast<const char*>(d.data()), static_cast<qsizetype>(d.size())), error);
  if (names.isEmpty()) emit backend_.error(error);
  return names.mid(0, 100);
}

void Race::check(const QUrl& run, const QString& game) {
  cancelCheck();
  check_result_.clear();
  check_progress_ = 0;
  cancel_ = std::make_shared<std::atomic<bool>>(false);
  emit checkChanged();
  const std::string firmware = backend_.session_.firmware_folder();
  const CoreRegistry& registry = backend_.registry_;
  pool_.start([this, cancel = cancel_, path = local_path(run), game, run, firmware, &registry] {
    QVariantMap out;
    Movie m;
    QString error;
    RaceCheck c;
    const std::vector<u8> image = read_whole(game);
    if (image.empty()) {
      c.problems.push_back("The game's file cannot be read");
    } else if (!read_run(path, m, error, false)) {
      c.problems.push_back(error.toStdString());
    } else {
      out = describe(m);
      const double all = static_cast<double>(std::max<u64>(1, m.frame_count()));
      c = check_race(registry, image, QFileInfo(game).fileName().toStdString(), m, firmware, [&](u64 done) {
        if (done % 600 < 60)
          QMetaObject::invokeMethod(this, [this, cancel, part = static_cast<double>(done) / all] {
            if (cancel != cancel_) return;
            check_progress_ = part;
            emit checkChanged();
          }, Qt::QueuedConnection);
        return !*cancel;
      });
    }
    QStringList problems;
    for (const std::string& p : c.problems) problems << QString::fromStdString(p);
    out["valid"] = c.valid;
    out["problems"] = problems;
    out["url"] = run;
    QMetaObject::invokeMethod(this, [this, cancel, out] {
      if (cancel != cancel_) return;  // (cancelled, or another began)
      cancel_.reset();
      check_result_ = out;
      check_progress_ = 1;
      emit checkChanged();
    }, Qt::QueuedConnection);
  });
}

void Race::cancelCheck() {
  if (!cancel_) return;
  *cancel_ = true;
  cancel_.reset();
  emit checkChanged();
}

void Race::clearCheck() {
  cancelCheck();
  check_result_.clear();
  emit checkChanged();
}

}  // namespace emu::frontend
