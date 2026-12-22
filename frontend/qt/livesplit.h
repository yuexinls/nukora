// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <QIODevice>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

namespace emu::frontend {

// The runner's own LiveSplit, run along with a race (race.h): started, split,
// undone and finished with it, its game time always the race's, counted in
// frames. Through LiveSplit's server: one command a line, over the named pipe
// it keeps open (Windows), else its TCP server on this computer, which the
// runner starts in LiveSplit. While on, it is looked for every kRetryMs; a
// race never waits for it.
class LiveSplit : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Backend.race.liveSplit")
  Q_PROPERTY(bool on READ on WRITE setOn NOTIFY onChanged)
  Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
 public:
  static constexpr int kRetryMs = 2000, kPort = 16834;
  explicit LiveSplit(QObject* parent = nullptr);
  ~LiveSplit() override;

  bool on() const { return on_; }
  void setOn(bool on);
  bool connected() const { return connected_; }

  // The race. Times as LiveSplit reads them: "1:23.456", "1:02:03.456".
  void ready();                           // the countdown: LiveSplit's last run is put away
  void start();
  void time(const QString& game_time);    // all the time
  void split(const QString& game_time);
  void finish(const QString& game_time, int skipped);  // (parts left out: LiveSplit's run ends all the same)
  void undo();
  void unfinish(int skipped);
  void drop();                            // given up

  // The segments' names in a LiveSplit splits file (.lss); empty and `error` if it is none.
  static QStringList segments(const QByteArray& file, QString& error);

  void setServer(const QString& local_name) { server_ = local_name; }  // (tests)

 signals:
  void onChanged();
  void connectedChanged();

 private:
  void look();
  void send(const QByteArray& commands);
  void lost();
  template <typename Socket>
  void watch(Socket* socket);

  bool on_ = false, connected_ = false;
  bool pipe_ = true;  // which to try next
  QString server_;
  QPointer<QIODevice> link_;
  QTimer retry_;
};

}  // namespace emu::frontend
