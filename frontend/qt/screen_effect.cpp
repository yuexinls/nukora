// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "frontend/qt/screen_effect.h"

#include <QSGMaterial>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace emu::frontend {

namespace {

using Kind = ScreenEffectNode::Kind;

struct ScreenMaterial final : QSGMaterial {
  explicit ScreenMaterial(Kind k) : kind(k) {}
  QSGMaterialType* type() const override {
    static QSGMaterialType tv, lcd;
    return kind == Kind::Tv ? &tv : &lcd;
  }
  QSGMaterialShader* createShader(QSGRendererInterface::RenderMode) const override;
  int compare(const QSGMaterial* other) const override {  // (one picture: never batched with another)
    return this == other ? 0 : this < other ? -1 : 1;
  }

  Kind kind;
  QSGTexture* texture = nullptr;
  std::array<float, 20> values{};  // source, target, look, more, back (see the shaders; source.w: the opacity, at draw time)
};

struct ScreenShader final : QSGMaterialShader {
  explicit ScreenShader(Kind kind) {
    const QString dir = QStringLiteral(":/qt/qml/Nukora/shaders/");
    setShaderFileName(VertexStage, dir + QStringLiteral("screen.vert.qsb"));
    setShaderFileName(FragmentStage, dir + (kind == Kind::Tv ? QStringLiteral("tv.frag.qsb") : QStringLiteral("lcd.frag.qsb")));
  }
  bool updateUniformData(RenderState& state, QSGMaterial* now, QSGMaterial*) override {
    char* data = state.uniformData()->data();
    const QMatrix4x4 m = state.combinedMatrix();
    std::memcpy(data, m.constData(), 64);
    std::array<float, 20> v = static_cast<ScreenMaterial*>(now)->values;
    v[3] = state.opacity();
    std::memcpy(data + 64, v.data(), sizeof v);
    return true;
  }
  void updateSampledImage(RenderState& state, int binding, QSGTexture** texture, QSGMaterial* now, QSGMaterial*) override {
    if (binding != 1) return;
    *texture = static_cast<ScreenMaterial*>(now)->texture;
    if (*texture) (*texture)->commitTextureOperations(state.rhi(), state.resourceUpdateBatch());
  }
};

QSGMaterialShader* ScreenMaterial::createShader(QSGRendererInterface::RenderMode) const { return new ScreenShader(kind); }

}  // namespace

ScreenEffectNode::ScreenEffectNode(Kind kind) : kind_(kind), geometry_(QSGGeometry::defaultAttributes_TexturedPoint2D(), 4) {
  static_assert(64 + sizeof(ScreenMaterial::values) == kUniformBytes);
  setGeometry(&geometry_);
  setMaterial(new ScreenMaterial(kind));
  setFlag(OwnsMaterial);
}

void ScreenEffectNode::set(QSGTexture* texture, const QRectF& rect, const Look& look) {
  auto* m = static_cast<ScreenMaterial*>(material());
  m->texture = texture;
  texture->setFiltering(QSGTexture::Linear);
  texture->setHorizontalWrapMode(QSGTexture::ClampToEdge);
  texture->setVerticalWrapMode(QSGTexture::ClampToEdge);
  const float w = float(look.picture.width()), h = float(look.picture.height()), dots = float(look.dots);
  const float pw = float(look.pixels.width()), ph = float(look.pixels.height());
  const size_t s = size_t(std::clamp(look.strength, 1, 3) - 1);
  if (kind_ == Kind::Tv) {
    //                           white  black  mask   blur  | colour blur, glow, curve, gain
    static constexpr float kLooks[3][8] = {{2.2f, 4.0f, 0.05f, 0.36f, 0.45f, 0.02f, 0.0f, 1.0f},
                                           {3.2f, 9.0f, 0.11f, 0.42f, 0.80f, 0.035f, 0.0f, 1.04f},
                                           {4.0f, 13.0f, 0.17f, 0.52f, 1.40f, 0.055f, 0.022f, 1.10f}};
    const float* k = kLooks[s];
    // A stripe a screen pixel wide, two on a 4K screen: about a third to a half of a dot.
    const float stripe = std::max(1.0f, std::floor(pw / dots / 4.2f));
    // (Smaller than twice its size, a mask only makes colour noise.)
    const float mask = k[2] * std::clamp(pw / dots - 1.5f, 0.0f, 1.0f);
    m->values = {w, h, dots, 1, pw, ph, stripe, ph / h, k[0], k[1], mask, k[3], k[4], k[5], k[6], k[7], 0, 0, 0, 0};
    m->setFlag(QSGMaterial::Blending, k[6] > 0);
  } else {
    //                           line   shown  stripes shadow | gain
    static constexpr float kMono[3][5] = {{0.12f, 0.22f, 0, 0.0f, 1}, {0.16f, 0.36f, 0, 0.10f, 1}, {0.20f, 0.55f, 0, 0.20f, 1}};
    static constexpr float kColor[3][5] = {{0.12f, 0.35f, 0.12f, 0, 1.06f}, {0.16f, 0.55f, 0.28f, 0, 1.18f}, {0.20f, 0.80f, 0.50f, 0, 1.35f}};
    const bool color = kind_ == Kind::LcdColor;
    const float* k = color ? kColor[s] : kMono[s];
    m->values = {w, h, dots, 1, pw, ph, 0, 0, k[0], k[1], k[2], k[3], k[4], 0, 0, 0,
                 float(look.behind.redF()), float(look.behind.greenF()), float(look.behind.blueF()), color ? 1.0f : 0.0f};
    m->setFlag(QSGMaterial::Blending, false);
  }
  QSGGeometry::updateTexturedRectGeometry(&geometry_, rect, QRectF(0, 0, 1, 1));
  markDirty(DirtyGeometry | DirtyMaterial);
}

}  // namespace emu::frontend
