// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "frontend/qt/ui_navigator.h"

#include <QGuiApplication>
#include <QKeyEvent>
#include <algorithm>
#include <cmath>

namespace emu::frontend {

namespace {

constexpr int kRepeatDelayMs = 380, kRepeatMs = 95;

bool is_arrow(int key) {
  return key == Qt::Key_Left || key == Qt::Key_Right || key == Qt::Key_Up || key == Qt::Key_Down;
}

QRectF on_screen(const QQuickItem* item) { return item->mapRectToScene(QRectF(0, 0, item->width(), item->height())); }

// Where the focus is seen: a list's current entry, not the whole list.
QRectF focus_rect(const QQuickItem* item) {
  if (auto* entry = item->property("currentItem").value<QQuickItem*>(); entry && entry->isVisible()) return on_screen(entry);
  return on_screen(item);
}

// Scrolls the pages around `item` (Flickables, not lists: those follow their
// current entry) until it is in view.
void show_item(QQuickItem* item) {
  constexpr qreal kMargin = 24;
  for (QQuickItem* p = item->parentItem(); p; p = p->parentItem()) {
    if (!p->inherits("QQuickFlickable") || p->inherits("QQuickItemView")) continue;
    auto* content = p->property("contentItem").value<QQuickItem*>();
    const qreal room = p->property("contentHeight").toReal() - p->height();
    if (!content || room <= 0) continue;
    const QRectF r = item->mapRectToItem(content, QRectF(0, 0, item->width(), item->height()));
    qreal y = p->property("contentY").toReal();
    if (r.top() - kMargin < y) y = r.top() - kMargin;
    if (r.bottom() + kMargin > y + p->height()) y = r.bottom() + kMargin - p->height();
    p->setProperty("contentY", std::clamp(y, 0.0, room));
  }
}

}  // namespace

UiNavigator::UiNavigator(QObject* parent) : QObject(parent) {
  connect(&repeat_, &QTimer::timeout, this, [this] {
    repeat_.setInterval(kRepeatMs);
    if (held_ && active_) press(held_);
    else repeat_.stop();
  });
}

void UiNavigator::setWindow(QQuickWindow* window) {
  if (window == window_) return;
  if (window_) window_->removeEventFilter(this);
  window_ = window;
  if (window_) window_->installEventFilter(this);
  emit windowChanged();
}

void UiNavigator::setBackend(Backend* backend) {
  if (backend == backend_) return;
  if (backend_) disconnect(backend_, nullptr, this, nullptr);
  backend_ = backend;
  if (backend_) connect(backend_, &Backend::uiPad, this, &UiNavigator::pad);
  emit backendChanged();
}

void UiNavigator::setActive(bool on) {
  if (on == active_) return;
  active_ = on;
  held_ = 0;
  repeat_.stop();
  emit activeChanged();
}

void UiNavigator::setPadUsed(bool on) {
  if (on == pad_used_) return;
  pad_used_ = on;
  emit padUsedChanged();
}

void UiNavigator::press(int key) {
  for (const QEvent::Type type : {QEvent::KeyPress, QEvent::KeyRelease}) {
    if (!window_) return;
    QKeyEvent event(type, key, Qt::NoModifier);
    QCoreApplication::sendEvent(window_, &event);
  }
}

void UiNavigator::pad(int button, bool down) {
  int key = 0;
  switch (static_cast<PadButton>(button)) {
    case PadButton::DpadLeft: key = Qt::Key_Left; break;
    case PadButton::DpadRight: key = Qt::Key_Right; break;
    case PadButton::DpadUp: key = Qt::Key_Up; break;
    case PadButton::DpadDown: key = Qt::Key_Down; break;
    default: break;
  }
  if (!down) {
    if (key && key == held_) {
      held_ = 0;
      repeat_.stop();
    }
    return;
  }
  if (!active_) return;
  setPadUsed(true);
  if (key) {
    held_ = key;
    repeat_.start(kRepeatDelayMs);
    press(key);
    return;
  }
  switch (static_cast<PadButton>(button)) {
    case PadButton::South: press(Qt::Key_Return); break;
    case PadButton::East: press(Qt::Key_Escape); break;  // (the filter below emits back)
    case PadButton::LeftShoulder: emit step(-1); break;
    case PadButton::RightShoulder: emit step(1); break;
    case PadButton::Start: emit start(); break;
    case PadButton::Back:
    case PadButton::Guide: emit menu(); break;
    case PadButton::North: emit option(); break;
    case PadButton::West: emit favorite(); break;
    default: break;
  }
}

// Gives an arrow key to the focused item, then to its parents, as the window
// would. Not the window itself: a popup accepts every key, wanted or not.
bool UiNavigator::offer(QKeyEvent* key) {
  QPointer<QQuickItem> item = window_->activeFocusItem();
  // A closed drop-down would change its choice on Up and Down: there they move on.
  if (item && item->inherits("QQuickComboBox"))
    if (const QObject* popup = item->property("popup").value<QObject*>(); popup && !popup->property("visible").toBool()) return false;
  while (item) {
    if (item->inherits("QQuickPopupItem")) {
      if (!item->parent() || !item->parent()->inherits("QQuickMenu")) return false;
      QCoreApplication::sendEvent(window_, key);  // (menus move their own selection)
      return true;
    }
    key->accept();
    QCoreApplication::sendEvent(item, key);
    if (key->isAccepted()) return true;
    if (item) item = item->parentItem();
  }
  return false;
}

bool UiNavigator::eventFilter(QObject* watched, QEvent* event) {
  if (watched != window_) return QObject::eventFilter(watched, event);
  if (event->type() == QEvent::MouseMove || event->type() == QEvent::MouseButtonPress) setPadUsed(false);
  if (event->type() != QEvent::KeyPress || delivering_ || !active_) return false;
  auto* ke = static_cast<QKeyEvent*>(event);
  if (ke->spontaneous()) setPadUsed(false);  // (from a real keyboard)
  const bool escape = ke->key() == Qt::Key_Escape;
  if (!escape && !is_arrow(ke->key())) return false;
  if (ke->modifiers() & ~Qt::KeypadModifier) return false;

  bool used = false;
  delivering_ = true;
  if (escape) {
    QCoreApplication::sendEvent(window_, event);
    used = event->isAccepted();
  } else {
    used = offer(ke);
  }
  delivering_ = false;
  if (!used) {
    if (escape) emit back();
    else move(ke->key());
  }
  event->accept();
  return true;
}

bool UiNavigator::move(int key) {
  if (!window_) return false;
  QQuickItem* from = window_->activeFocusItem();
  if (!from) from = window_->contentItem();

  // Everything Tab would reach from here (in a dialog: only the dialog's).
  QList<QQuickItem*> stops;
  for (QQuickItem* i = from->nextItemInFocusChain(); i && i != from && !stops.contains(i) && stops.size() < 400;
       i = i->nextItemInFocusChain())
    if (i->isVisible() && i->isEnabled() && i->activeFocusOnTab() && i->width() > 0) stops.push_back(i);

  const QRectF a = focus_rect(from);
  // (In a list, its current entry has the focus: the list is the stop.)
  const QQuickItem* here = from;
  while (here && !here->activeFocusOnTab()) here = here->parentItem();
  const bool nowhere = here == nullptr;
  QQuickItem* best = nullptr;
  qreal best_score = 0;
  for (QQuickItem* i : stops) {
    if (i == here || (here && i->isAncestorOf(here))) continue;
    const QRectF b = on_screen(i);
    qreal ahead, aside;  // how far in the direction, and how far beside the way there
    const qreal gap_x = std::max({0.0, b.left() - a.right(), a.left() - b.right()});
    const qreal gap_y = std::max({0.0, b.top() - a.bottom(), a.top() - b.bottom()});
    switch (key) {
      case Qt::Key_Left: ahead = a.left() - b.right(); aside = gap_y; break;
      case Qt::Key_Right: ahead = b.left() - a.right(); aside = gap_y; break;
      case Qt::Key_Up: ahead = a.top() - b.bottom(); aside = gap_x; break;
      default: ahead = b.top() - a.bottom(); aside = gap_x; break;
    }
    if (nowhere) ahead = std::max(ahead, 0.0);
    if (ahead < -2) continue;
    const bool sideways = key == Qt::Key_Left || key == Qt::Key_Right;
    if (sideways && !nowhere && aside > 160) continue;  // (another part of the window, not "beside")
    const qreal off = sideways ? std::abs(b.center().y() - a.center().y()) : std::abs(b.left() - a.left());
    const qreal score = nowhere ? b.top() * 4 + b.left() : std::max(ahead, 0.0) + aside * 0.5 + off * 0.05 +
                                   (sideways && aside > 0 ? 1000 : 0);  // (left and right: the same row first)
    if (!best || score < best_score) {
      best = i;
      best_score = score;
    }
  }
  if (!best) return false;
  best->forceActiveFocus(Qt::TabFocusReason);
  show_item(best);
  return true;
}

}  // namespace emu::frontend
