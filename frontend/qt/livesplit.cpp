// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "frontend/qt/livesplit.h"

#include <QHostAddress>
#include <QLocalSocket>
#include <QTcpSocket>
#include <QXmlStreamReader>

namespace emu::frontend {

LiveSplit::LiveSplit(QObject* parent) : QObject(parent) {
#ifdef Q_OS_WIN
  server_ = QStringLiteral("LiveSplit");  // (its named pipe, on this computer)
#endif
  retry_.setInterval(kRetryMs);
  connect(&retry_, &QTimer::timeout, this, &LiveSplit::look);
}

LiveSplit::~LiveSplit() {
  if (link_) link_->disconnect(this);
}

void LiveSplit::setOn(bool on) {
  if (on == on_) return;
  on_ = on;
  if (on) {
    pipe_ = true;
    look();
    retry_.start();
  } else {
    retry_.stop();
    lost();
  }
  emit onChanged();
}

template <typename Socket>
void LiveSplit::watch(Socket* socket) {
  link_ = socket;
  connect(socket, &Socket::connected, this, [this] {
    connected_ = true;
    emit connectedChanged();
  });
  connect(socket, &Socket::disconnected, this, &LiveSplit::lost, Qt::QueuedConnection);
  connect(socket, &Socket::errorOccurred, this, &LiveSplit::lost, Qt::QueuedConnection);
  connect(socket, &QIODevice::readyRead, this, [this] {
    if (link_) link_->readAll();  // (nothing is asked of it)
  });
}

void LiveSplit::look() {
  if (link_) return;
  if (pipe_ && !server_.isEmpty()) {
    auto* s = new QLocalSocket(this);
    watch(s);
    s->connectToServer(server_, QIODevice::ReadWrite);
  } else {
    auto* s = new QTcpSocket(this);
    watch(s);
    s->connectToHost(QHostAddress(QHostAddress::LocalHost), kPort);
  }
  pipe_ = !pipe_;
}

void LiveSplit::lost() {
  if (link_) {
    link_->disconnect(this);
    link_->deleteLater();
    link_ = nullptr;
  }
  if (!connected_) return;
  connected_ = false;
  emit connectedChanged();
}

void LiveSplit::send(const QByteArray& commands) {
  constexpr qint64 kStuck = 64 * 1024;  // (it stopped reading: let go of it)
  if (!connected_ || !link_) return;
  if (link_->bytesToWrite() > kStuck) return lost();
  link_->write(commands);
}

void LiveSplit::ready() { send("reset\r\n"); }

// The clock runs on LiveSplit's own real time; the game time is only what we say.
void LiveSplit::start() {
  send("starttimer\r\ninitgametime\r\npausegametime\r\nsetgametime 0:00.000\r\nswitchto gametime\r\n");
}

void LiveSplit::time(const QString& t) { send("setgametime " + t.toLatin1() + "\r\n"); }
void LiveSplit::split(const QString& t) { send("setgametime " + t.toLatin1() + "\r\nsplit\r\n"); }

void LiveSplit::finish(const QString& t, int skipped) {
  send("setgametime " + t.toLatin1() + "\r\n" + QByteArray("skipsplit\r\n").repeated(skipped) + "split\r\n");
}

void LiveSplit::undo() { send("unsplit\r\n"); }
void LiveSplit::unfinish(int skipped) { send(QByteArray("unsplit\r\n").repeated(skipped + 1)); }
void LiveSplit::drop() { send("reset\r\n"); }

QStringList LiveSplit::segments(const QByteArray& file, QString& error) {
  QStringList names;
  QXmlStreamReader xml(file);
  if (!xml.readNextStartElement() || xml.name() != QLatin1String("Run")) {
    error = QStringLiteral("This is not a LiveSplit splits file");
    return {};
  }
  while (xml.readNextStartElement()) {
    if (xml.name() != QLatin1String("Segments")) {
      xml.skipCurrentElement();
      continue;
    }
    while (xml.readNextStartElement()) {  // Segment
      while (xml.readNextStartElement()) {
        if (xml.name() != QLatin1String("Name")) {
          xml.skipCurrentElement();
          continue;
        }
        QString name = xml.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
        // Subsplits: "-Part", and the group's last "{Group} Part".
        if (name.startsWith('-')) name = name.mid(1).trimmed();
        else if (name.startsWith('{') && name.contains('}')) name = name.mid(name.indexOf('}') + 1).trimmed();
        names << (name.isEmpty() ? QStringLiteral("Part %1").arg(names.size() + 1) : name.left(60));
      }
    }
  }
  if (xml.hasError() || names.isEmpty()) {
    error = xml.hasError() ? QStringLiteral("This splits file is damaged") : QStringLiteral("This splits file has no segments");
    return {};
  }
  return names;
}

}  // namespace emu::frontend
