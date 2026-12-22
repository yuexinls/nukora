// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "frontend/qt/emulator_view.h"

#include <QImage>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGTexture>
#include <QSGRendererInterface>
#include <algorithm>
#include <memory>

#include "frontend/qt/qt_keys.h"
#include "frontend/qt/screen_effect.h"

namespace emu::frontend {

namespace {

// Holds the texture its image node shows: the node does not own it, so that
// replacing it every frame never depends on what setTexture() does with the
// old one. Children are destroyed after this, and never touch the texture.
class FrameNode : public QSGNode {
 public:
  QSGImageNode* image = nullptr;       // one of these two
  ScreenEffectNode* effect = nullptr;
  std::unique_ptr<QSGTexture> texture;
};

}  // namespace

EmulatorView::EmulatorView(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents, true);
  setFlag(ItemIsFocusScope, false);
  setAcceptedMouseButtons(Qt::LeftButton);
  setActiveFocusOnTab(false);  // Tab is fast-forward
}

void EmulatorView::setBackend(Backend* backend) {
  if (backend == backend_) return;
  if (backend_) disconnect(backend_, nullptr, this, nullptr);
  backend_ = backend;
  if (backend_) {
    connect(backend_, &Backend::frameReady, this, &EmulatorView::onFrame);
    connect(backend_, &Backend::renderWanted, this, [this] { update(); });
    connect(backend_, &Backend::gameChanged, this, &EmulatorView::relayout);  // another system's pixel shape
    if (window()) backend_->attachWindow(window());
    report_shown_size();
  }
  emit backendChanged();
  update();
}

void EmulatorView::setIntegerScale(bool on) {
  if (on == integer_scale_) return;
  integer_scale_ = on;
  emit integerScaleChanged();
  relayout();
}

void EmulatorView::setTvShape(bool on) {
  if (on == tv_shape_) return;
  tv_shape_ = on;
  emit tvShapeChanged();
  relayout();
}

void EmulatorView::setSmoothPixels(bool on) {
  if (on == smooth_) return;
  smooth_ = on;
  emit smoothPixelsChanged();
  report_shown_size();
  update();
}

void EmulatorView::setTvEffect(int strength) {
  strength = std::clamp(strength, 0, 3);
  if (strength == tv_effect_) return;
  tv_effect_ = strength;
  emit tvEffectChanged();
  update();
}

void EmulatorView::setLcdEffect(int strength) {
  strength = std::clamp(strength, 0, 3);
  if (strength == lcd_effect_) return;
  lcd_effect_ = strength;
  emit lcdEffectChanged();
  update();
}

bool EmulatorView::effectsPossible() const {
  return QQuickWindow::sceneGraphBackend() != QLatin1String("software") &&
         (!window() || window()->rendererInterface()->graphicsApi() != QSGRendererInterface::Software);
}

void EmulatorView::onFrame() {
  const FrameCopy& f = backend_->frame();
  const QSize display(f.display_width > 0 ? f.display_width : f.width,
                      f.display_height > 0 ? f.display_height : f.height);
  if (display != display_ && !display.isEmpty()) {
    display_ = display;
    relayout();
  }
  update();
}

void EmulatorView::relayout() {
  const qreal dpr = window() ? window()->effectiveDevicePixelRatio() : 1.0;
  const qreal par = tv_shape_ && backend_ ? backend_->pixelAspect() : 1.0;
  const QRectF r = picture_rect(size(), display_, dpr, integer_scale_, par);
  if (r != picture_rect_) {
    picture_rect_ = r;
    emit pictureRectChanged();
  }
  report_shown_size();
  update();
}

void EmulatorView::report_shown_size() {
  if (!backend_) return;
  const qreal dpr = window() ? window()->effectiveDevicePixelRatio() : 1.0;
  const QSize shown(qRound(picture_rect_.width() * dpr), qRound(picture_rect_.height() * dpr));
  backend_->setShownPicture(shown, smooth_);
}

void EmulatorView::itemChange(ItemChange change, const ItemChangeData& data) {
  QQuickItem::itemChange(change, data);
  if (change == ItemSceneChange && backend_) backend_->attachWindow(data.window);
  if (change == ItemSceneChange) emit effectsPossibleChanged();
}

void EmulatorView::geometryChange(const QRectF& now, const QRectF& before) {
  QQuickItem::geometryChange(now, before);
  relayout();
}

QSGNode* EmulatorView::updatePaintNode(QSGNode* old, UpdatePaintNodeData*) {
  auto* node = static_cast<FrameNode*>(old);
  const FrameCopy* f = backend_ ? &backend_->frame() : nullptr;
  if (!f || f->pixels.empty() || picture_rect_.isEmpty()) {
    delete node;
    uploaded_serial_ = 0;
    return nullptr;
  }
  if (!node) {
    node = new FrameNode;
    uploaded_serial_ = 0;
  }
  // How to draw it: plain, or as the console's screen did.
  const emu::Screen screen = backend_->screen();
  const int strength = !effectsPossible() ? 0 : screen == emu::Screen::Tv ? tv_effect_ : lcd_effect_;
  const auto kind = screen == emu::Screen::Tv    ? ScreenEffectNode::Kind::Tv
                    : screen == emu::Screen::Lcd ? ScreenEffectNode::Kind::Lcd
                                                 : ScreenEffectNode::Kind::LcdColor;
  if (f->serial != uploaded_serial_ || !node->texture) {
    // 0x00RRGGBB -> 0xffRRGGBB (QImage::Format_RGB32 wants the top byte set).
    QImage img(f->width, f->height, QImage::Format_RGB32);
    for (int y = 0; y < f->height; ++y) {
      const u32* src = f->pixels.data() + static_cast<size_t>(y) * static_cast<size_t>(f->width);
      auto* dst = reinterpret_cast<u32*>(img.scanLine(y));
      for (int x = 0; x < f->width; ++x) dst[x] = src[x] | 0xff000000u;
    }
    std::unique_ptr<QSGTexture> texture(window()->createTextureFromImage(img));
    if (!texture) return node;
    if (node->image) node->image->setTexture(texture.get());
    node->texture = std::move(texture);  // the old one goes only now
    uploaded_serial_ = f->serial;
  }
  if (strength > 0) {
    if (node->image) {
      node->removeChildNode(node->image);
      delete node->image;
      node->image = nullptr;
    }
    if (node->effect && node->effect->kind() != kind) {
      node->removeChildNode(node->effect);
      delete node->effect;
      node->effect = nullptr;
    }
    if (!node->effect) {
      node->effect = new ScreenEffectNode(kind);
      node->appendChildNode(node->effect);
    }
    const qreal dpr = window()->effectiveDevicePixelRatio();
    node->effect->set(node->texture.get(), picture_rect_,
                      {kind, strength, QSize(f->width, f->height), display_.width(), picture_rect_.size() * dpr,
                       backend_->panelColor()});  // (always marked changed: see below)
    return node;
  }
  if (node->effect) {
    node->removeChildNode(node->effect);
    delete node->effect;
    node->effect = nullptr;
  }
  if (!node->image) {
    node->image = window()->createImageNode();
    node->image->setOwnsTexture(false);
    node->image->setTexture(node->texture.get());
    node->appendChildNode(node->image);
  }
  const QSGTexture::Filtering filter = smooth_ ? QSGTexture::Linear : QSGTexture::Nearest;
  node->image->setFiltering(filter);
  node->texture->setFiltering(filter);
  // Always changed: with display sync the window refreshes every vsync, and a
  // scene with nothing changed might not be presented (no frameSwapped, no tick).
  node->image->markDirty(QSGNode::DirtyMaterial);
  node->image->setRect(picture_rect_);
  node->image->setSourceRect(QRectF(0, 0, f->width, f->height));
  return node;
}

void EmulatorView::keyPressEvent(QKeyEvent* e) {
  const Key k = key_from_qt(e->key(), e->nativeScanCode(), e->nativeVirtualKey(), e->modifiers());
  if (k == Key::Unknown || !backend_) return QQuickItem::keyPressEvent(e);
  if (!e->isAutoRepeat()) backend_->key(k, true);
  e->accept();
}

void EmulatorView::keyReleaseEvent(QKeyEvent* e) {
  const Key k = key_from_qt(e->key(), e->nativeScanCode(), e->nativeVirtualKey(), e->modifiers());
  if (k == Key::Unknown || !backend_) return QQuickItem::keyReleaseEvent(e);
  if (!e->isAutoRepeat()) backend_->key(k, false);
  e->accept();
}

void EmulatorView::mousePressEvent(QMouseEvent* e) {
  forceActiveFocus(Qt::MouseFocusReason);
  e->accept();
}

}  // namespace emu::frontend
