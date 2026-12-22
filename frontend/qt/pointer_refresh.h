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

namespace emu::frontend {

// Keeps a window presenting while the mouse moves over it. On a variable
// refresh rate screen (G-SYNC or FreeSync, on for windows too) the screen
// refreshes when the front window presents, and Qt Quick presents only when
// something changed: over a still page the screen drops to its lowest rate, and
// the mouse pointer, drawn by the screen, stutters although nothing is slow.
// Costs nothing while the mouse is still.
class PointerRefresh : public QObject {
 public:
  static constexpr qint64 kAfterMs = 500;   // go on this long after the last movement
  static constexpr qint64 kShortestMs = 2;  // (presents that do not wait for the screen: not a busy loop)

  explicit PointerRefresh(QQuickWindow* window, QObject* parent = nullptr);
  bool running() const { return running_; }

 private:
  bool eventFilter(QObject* watched, QEvent* event) override;
  void presented();

  QPointer<QQuickWindow> window_;
  QElapsedTimer moved_, asked_;
  bool running_ = false;
};

}  // namespace emu::frontend
