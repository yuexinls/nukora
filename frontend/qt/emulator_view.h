// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <QPointer>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

#include "frontend/qt/backend.h"

namespace emu::frontend {

// The game picture, drawn by Qt Quick's scene graph (no second window): the
// backend's newest frame becomes a texture, scaled with nearest-neighbour
// filtering, centred, with the console's display shape, by whole pixels unless
// integerScale is off, or as a TV or an LCD showed it (screen_effect.h). It also takes the keyboard (it has the focus) and hands
// the game keys to the backend.
class EmulatorView : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(emu::frontend::Backend* backend READ backend WRITE setBackend NOTIFY backendChanged)
  Q_PROPERTY(bool integerScale READ integerScale WRITE setIntegerScale NOTIFY integerScaleChanged)
  Q_PROPERTY(bool tvShape READ tvShape WRITE setTvShape NOTIFY tvShapeChanged)
  Q_PROPERTY(bool smoothPixels READ smoothPixels WRITE setSmoothPixels NOTIFY smoothPixelsChanged)
  // The look of the console's screen: 0 off, 1 light, 2 standard, 3 strong; for
  // the consoles of a TV and for the handhelds.
  Q_PROPERTY(int tvEffect READ tvEffect WRITE setTvEffect NOTIFY tvEffectChanged)
  Q_PROPERTY(int lcdEffect READ lcdEffect WRITE setLcdEffect NOTIFY lcdEffectChanged)
  // Whether they can be drawn here (not by the software renderer).
  Q_PROPERTY(bool effectsPossible READ effectsPossible NOTIFY effectsPossibleChanged)
  Q_PROPERTY(QRectF pictureRect READ pictureRect NOTIFY pictureRectChanged)

 public:
  explicit EmulatorView(QQuickItem* parent = nullptr);

  Backend* backend() const { return backend_; }
  void setBackend(Backend* backend);
  bool integerScale() const { return integer_scale_; }
  void setIntegerScale(bool on);
  QRectF pictureRect() const { return picture_rect_; }
  // The console's TV pixel shape (SystemInfo::pixel_aspect) instead of square pixels.
  bool tvShape() const { return tv_shape_; }
  void setTvShape(bool on);
  // Linear filtering instead of sharp pixels (visible when not scaling by whole pixels).
  bool smoothPixels() const { return smooth_; }
  void setSmoothPixels(bool on);
  int tvEffect() const { return tv_effect_; }
  void setTvEffect(int strength);
  int lcdEffect() const { return lcd_effect_; }
  void setLcdEffect(int strength);
  bool effectsPossible() const;

 signals:
  void backendChanged();
  void integerScaleChanged();
  void tvShapeChanged();
  void smoothPixelsChanged();
  void tvEffectChanged();
  void lcdEffectChanged();
  void effectsPossibleChanged();
  void pictureRectChanged();

 protected:
  QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData*) override;
  void geometryChange(const QRectF& now, const QRectF& before) override;
  void keyPressEvent(QKeyEvent* e) override;
  void keyReleaseEvent(QKeyEvent* e) override;
  void mousePressEvent(QMouseEvent* e) override;
  void itemChange(ItemChange change, const ItemChangeData& data) override;

 private:
  void onFrame();
  void relayout();
  void report_shown_size();  // to the backend, for screenshots as shown

  QPointer<Backend> backend_;
  bool integer_scale_ = true;
  bool tv_shape_ = false;
  bool smooth_ = false;
  int tv_effect_ = 0, lcd_effect_ = 0;
  QSize display_{256, 240};
  QRectF picture_rect_;
  u64 uploaded_serial_ = 0;  // render thread
};

}  // namespace emu::frontend
