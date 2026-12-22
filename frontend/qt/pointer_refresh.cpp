// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.
#include "frontend/qt/pointer_refresh.h"

#include <QEvent>
#include <QTimer>

namespace emu::frontend {

PointerRefresh::PointerRefresh(QQuickWindow* window, QObject* parent) : QObject(parent), window_(window) {
  window->installEventFilter(this);
  // (Emitted on the render thread: queued to this one.)
  connect(window, &QQuickWindow::frameSwapped, this, &PointerRefresh::presented, Qt::QueuedConnection);
}

bool PointerRefresh::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::MouseMove && window_) {
    moved_.start();
    if (!running_) {
      running_ = true;
      asked_.start();
      window_->update();
    }
  } else if (event->type() == QEvent::Leave || event->type() == QEvent::Hide) {
    running_ = false;
  }
  return QObject::eventFilter(watched, event);
}

void PointerRefresh::presented() {
  if (!running_ || !window_) return;
  if (moved_.elapsed() > kAfterMs || !window_->isExposed()) {
    running_ = false;
    return;
  }
  const qint64 since = asked_.restart();
  if (since >= kShortestMs) {
    window_->update();
  } else {
    QTimer::singleShot(kShortestMs, this, [this] {
      if (running_ && window_) window_->update();
    });
  }
}

}  // namespace emu::frontend
