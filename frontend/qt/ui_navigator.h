// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <QKeyEvent>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include "frontend/qt/backend.h"

namespace emu::frontend {

// The interface without a mouse. Arrow keys that nothing used (a list at its
// end, a button) move the focus to the nearest control in that direction; a
// gamepad's D-pad and left stick are arrow keys that repeat, its South button
// Return and its East button Escape. What the pages decide themselves comes
// as signals. Works while `active`; in a game the keys are the game's.
class UiNavigator : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QQuickWindow* window READ window WRITE setWindow NOTIFY windowChanged)
  Q_PROPERTY(emu::frontend::Backend* backend READ backend WRITE setBackend NOTIFY backendChanged)
  Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
  // The last thing used was a gamepad (the hint bar shows then).
  Q_PROPERTY(bool padUsed READ padUsed NOTIFY padUsedChanged)

 public:
  explicit UiNavigator(QObject* parent = nullptr);

  QQuickWindow* window() const { return window_; }
  void setWindow(QQuickWindow* window);
  Backend* backend() const { return backend_; }
  void setBackend(Backend* backend);
  bool active() const { return active_; }
  void setActive(bool on);
  bool padUsed() const { return pad_used_; }

  // Moves the focus towards `key` (Qt::Key_Left, ...); false if nothing is there.
  Q_INVOKABLE bool move(int key);
  Q_INVOKABLE void press(int key);  // a key press and release to the window

 signals:
  void windowChanged();
  void backendChanged();
  void activeChanged();
  void padUsedChanged();
  void back();            // Escape or East, and no popup or field took it
  void step(int by);      // the shoulder buttons: -1 or 1
  void start();           // Start: play what is selected
  void menu();            // Back or the guide button: Nukora's menu
  void option();          // North: what can be done with the selected thing
  void favorite();        // West

 private:
  bool eventFilter(QObject* watched, QEvent* event) override;
  void pad(int button, bool down);
  bool offer(QKeyEvent* key);  // whether something under the focus used it
  void setPadUsed(bool on);

  QPointer<QQuickWindow> window_;
  QPointer<Backend> backend_;
  bool active_ = false, pad_used_ = false, delivering_ = false;
  int held_ = 0;  // the direction key a gamepad holds
  QTimer repeat_;
};

}  // namespace emu::frontend
