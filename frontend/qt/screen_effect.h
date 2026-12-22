// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once
#include <QColor>
#include <QRectF>
#include <QSGGeometryNode>
#include <QSGTexture>
#include <QSize>

namespace emu::frontend {

// The game picture as a screen of its time showed it, drawn by a shader
// (shaders/): a tube TV, or a Game Boy's LCD. Used by EmulatorView instead of
// a plain image. Not with Qt Quick's software renderer, which has no shaders.
class ScreenEffectNode final : public QSGGeometryNode {
 public:
  enum class Kind { Tv, Lcd, LcdColor };
  struct Look {
    Kind kind = Kind::Tv;
    int strength = 1;        // 1 light, 2 standard, 3 strong
    QSize picture;           // the texture's pixels
    int dots = 256;          // the picture's width in the console's own pixels
    QSizeF pixels;           // its size on the screen, in screen pixels
    QColor behind;           // Lcd: the panel (its lightest shade)
  };
  static constexpr int kUniformBytes = 144;

  explicit ScreenEffectNode(Kind kind);
  Kind kind() const { return kind_; }
  void set(QSGTexture* texture, const QRectF& rect, const Look& look);

 private:
  Kind kind_;
  QSGGeometry geometry_;
};

}  // namespace emu::frontend
