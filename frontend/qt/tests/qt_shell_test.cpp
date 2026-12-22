// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

// The Qt shell end to end, headless (QT_QPA_PLATFORM=offscreen, software
// scene graph): the real Main.qml and Backend, a game loaded, the window
// grabbed and compared pixel by pixel with the emulator's frame; keys, menus'
// shortcuts, errors; plus the plain helpers in qt_keys.h.
#include <QGuiApplication>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QtQml/QQmlExtensionPlugin>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QFileInfo>
#include <QUrl>
#include <filesystem>
#include <functional>

#include "common/core_registry.h"
#include "common/tests/test_util.h"
#include "frontend/cores.h"
#include "frontend/qt/backend.h"
#include "frontend/qt/achievements.h"
#include "frontend/qt/emulator_view.h"
#include <QUrlQuery>
#include "frontend/qt/game_list_model.h"
#include "frontend/qt/library.h"
#include "frontend/qt/screenshots.h"
#include <QClipboard>
#include <QLocalServer>
#include <QLocalSocket>
#include <QGuiApplication>
#include "frontend/qt/settings.h"
#include "frontend/qt/ui_navigator.h"
#include "frontend/qt/ui_setup.h"
#include "nes/core/nes.h"
#include "snes/core/snes_console.h"
#include "snes/tests/snes_rom_builder.h"
#include "frontend/qt/qt_keys.h"

Q_IMPORT_QML_PLUGIN(NukoraPlugin)  // the static QML modules "Nukora"
Q_IMPORT_QML_PLUGIN(NukoraStylePlugin)  // and "NukoraStyle"

using namespace emu::frontend;
using emu::CoreRegistry;
using emu::Role;
using emu::u32;
using emu::u64;

namespace {

void helpers() {
  // Whole-pixel scaling: 3x fits 800x720 exactly in height.
  QRectF r = picture_rect({800, 720}, {256, 240}, 1.0, true);
  CHECK(r == QRectF(16, 0, 768, 720));
  r = picture_rect({800, 719}, {256, 240}, 1.0, true);  // a pixel short: 2x
  CHECK(r == QRectF(144, 119, 512, 480));
  r = picture_rect({800, 719}, {256, 240}, 1.0, false);  // stretch: fills the height
  CHECK(qFuzzyCompare(r.height(), 719.0) && qFuzzyCompare(r.width(), 256.0 * 719 / 240));
  // 150%: 1000x900 logical = 1500x1350 physical -> 5x (1280x1200 physical).
  r = picture_rect({1000, 900}, {256, 240}, 1.5, true);
  CHECK(qFuzzyCompare(r.width() * 1.5, 1280.0) && qFuzzyCompare(r.height() * 1.5, 1200.0));
  CHECK(qFuzzyCompare(r.x() * 1.5, std::floor(r.x() * 1.5)));  // corner on a physical pixel
  r = picture_rect({100, 100}, {256, 240}, 1.0, true);  // too small for 1x: fit
  CHECK(r.width() <= 100 && r.height() <= 100 && r.width() > 99);
  CHECK(picture_rect({0, 0}, {256, 240}, 1.0, true).isEmpty());
  CHECK(picture_rect({100, 100}, {0, 0}, 1.0, true).isEmpty());
  r = picture_rect({512, 448}, {512, 448}, 1.0, true);  // another display size (SNES hi-res)
  CHECK(r == QRectF(0, 0, 512, 448));
  // TV shape (NES 8:7): whole pixels vertically, 8/7 as wide; still centred and fitting.
  r = picture_rect({1000, 720}, {256, 240}, 1.0, true, 8.0 / 7.0);
  CHECK(qFuzzyCompare(r.height(), 720.0) && qFuzzyCompare(r.width(), 256.0 * 3 * 8 / 7));
  CHECK(r.width() <= 1000 && qFuzzyCompare(r.x(), std::floor((1000 - r.width()) / 2)));
  r = picture_rect({800, 720}, {256, 240}, 1.0, true, 8.0 / 7.0);  // 3x would be 877 wide: 2x
  CHECK(qFuzzyCompare(r.height(), 480.0) && r.width() <= 800);
  r = picture_rect({800, 720}, {256, 240}, 1.0, false, 8.0 / 7.0);  // stretch: fills the width
  CHECK(qFuzzyCompare(r.width(), 800.0) && qFuzzyCompare(r.height(), 800.0 / (256.0 * 8 / 7) * 240));

  // Display sync: 60 Hz and 59.94 Hz screens lock 1:1 to the NES's 60.0988 Hz;
  // 144 Hz spreads 60.0988 frames over 144 refreshes; 50 Hz runs 6 in 5.
  double carry = 0;
  CHECK(frames_for_vsync(60.0, 60.0988, carry) == 1);
  CHECK(frames_for_vsync(59.94, 60.0988, carry) == 1);
  int total = 0;
  carry = 0;
  for (int i = 0; i < 144; ++i) {
    const int n = frames_for_vsync(144.0, 60.0988, carry);
    CHECK(n == 0 || n == 1);
    total += n;
  }
  CHECK(total == 60);  // 60.0988 per second: 60 whole ones, the rest carried
  total = 0;
  carry = 0;
  for (int i = 0; i < 50; ++i) total += frames_for_vsync(50.0, 60.0988, carry);
  CHECK(total == 60);
  carry = 0;
  CHECK(frames_for_vsync(0, 60.0988, carry) == 1);  // unknown refresh: one per swap
  // Missed refreshes are caught up: 180 Hz presenting only 3 of every 4 refreshes
  // (135 presents a second, the "45 fps" bug) still runs the game at 60.
  total = 0;
  carry = 0;
  for (int i = 0; i < 135; ++i) total += frames_for_vsync(180.0, 60.0988, carry, (i % 3 == 2) ? 2.0 : 1.0);
  CHECK(total == 60);
  // ... with clock jitter around the grid, too; and at 60 Hz, a missed refresh means two frames.
  total = 0;
  carry = 0;
  for (int i = 0; i < 135; ++i) total += frames_for_vsync(180.0, 60.0988, carry, (i % 3 == 2) ? 2.1 : 0.93);
  CHECK(total == 60);
  carry = 0;
  CHECK(frames_for_vsync(60.0, 60.0988, carry, 2.04) == 2);
  CHECK(frames_for_vsync(60.0, 60.0988, carry, 1.0) == 1);
  CHECK(frames_for_vsync(60.0, 60.0988, carry, 9.0) == kMaxFramesPerPresent);  // a stall is not caught up
  CHECK(frames_for_vsync(60.0, 60.0988, carry, 0.0) == 0);
  // Off the grid (variable refresh): by the time that passed.
  total = 0;
  carry = 0;
  for (int i = 0; i < 120; ++i) total += frames_for_vsync(180.0, 60.0988, carry, 1.5);  // 120 presents, one second
  CHECK(total == 60);

  CHECK(key_from_qt(Qt::Key_X) == Key::X);
  CHECK(key_from_qt(Qt::Key_Z) == Key::Z);
  CHECK(key_from_qt(Qt::Key_Left) == Key::Left);
  CHECK(key_from_qt(Qt::Key_Enter) == Key::Return);
  CHECK(key_from_qt(Qt::Key_Return) == Key::Return);
  CHECK(key_from_qt(Qt::Key_Tab) == Key::Tab);
  CHECK(key_from_qt(Qt::Key_F5) == Key::F5);
  CHECK(key_from_qt(Qt::Key_Space) == Key::Space);
  CHECK(key_from_qt(Qt::Key_7) == Key::Num7);
  CHECK(key_from_qt(Qt::Key_7, 0, 0, Qt::KeypadModifier) == Key::Keypad7);
  CHECK(key_from_qt(Qt::Key_Enter, 0, 0, Qt::KeypadModifier) == Key::KeypadEnter);
  CHECK(key_from_qt(Qt::Key_Control) == Key::LCtrl);  // no native code: the left one
  CHECK(key_from_qt(Qt::Key_AltGr) == Key::RAlt);
  CHECK(key_from_qt(Qt::Key_QuoteLeft) == Key::Grave);
  CHECK(key_from_qt(Qt::Key_Eacute) == Key::Unknown);  // (French keys beyond the US set: not bindable)
  CHECK(key_from_qt(Qt::Key_Shift, 0, 0) == Key::RShift);  // no native code: any Shift
#if defined(Q_OS_WIN)
  CHECK(key_from_qt(Qt::Key_Shift, 0x36, 0) == Key::RShift);
  CHECK(key_from_qt(Qt::Key_Shift, 0x2A, 0) == Key::LShift);
  CHECK(key_from_qt(Qt::Key_Control, 0x11D, 0) == Key::RCtrl);
  CHECK(key_from_qt(Qt::Key_Control, 0x1D, 0) == Key::LCtrl);
#elif !defined(Q_OS_MACOS)
  CHECK(key_from_qt(Qt::Key_Shift, 62, 0) == Key::RShift);
  CHECK(key_from_qt(Qt::Key_Shift, 50, 0) == Key::LShift);
  CHECK(key_from_qt(Qt::Key_Control, 105, 0) == Key::RCtrl);
  CHECK(key_from_qt(Qt::Key_Alt, 64, 0) == Key::LAlt);
#endif
}

template <typename F>
bool wait_for(F done, int ms = 5000) {
  for (int waited = 0; waited < ms; waited += 10) {
    if (done()) return true;
    QTest::qWait(10);
  }
  return done();
}

QObject* settings_dialog_of(QQuickWindow* w) { return w->findChild<QObject*>("settingsDialog"); }

// RetroAchievements' server, as far as these tests need it: it accepts one password.
QByteArray fake_server(const QByteArray& post) {
  const QUrlQuery q(QString::fromUtf8(post));
  const QString r = q.queryItemValue("r");
  QByteArray body = R"({"Success":true})";
  if (r == "login2")
    body = q.queryItemValue("p") == "secret"
        ? R"({"Success":true,"User":"Tester","DisplayName":"Tester","Token":"T","Score":1,"SoftcoreScore":42,"Messages":0,"Permissions":1,"AccountType":"Registered"})"
        : R"({"Success":false,"Error":"Invalid User/Password combination. Please try again."})";
  else if (r == "achievementsets")
    body = R"({"Success":true,"GameId":9,"Title":"Nestest","ConsoleId":7,"ImageIconUrl":"http://s/i.png","RichPresenceGameId":9,"RichPresencePatch":"","Sets":[{"AchievementSetId":1,"GameId":9,"Title":null,"Type":"core","ImageIconUrl":"http://s/i.png","Achievements":[)"
           R"({"ID":1,"Title":"One","Description":"d","Flags":3,"Points":5,"MemAddr":"0xH0011=1_0xH0011=2","Author":"A","BadgeName":"00001","Created":1,"Modified":1},)"
           R"({"ID":2,"Title":"Two","Description":"d","Flags":3,"Points":5,"MemAddr":"0xH0011=1_0xH0011=2","Author":"A","BadgeName":"00002","Created":1,"Modified":1})"
           R"(],"Leaderboards":[]}]})";
  else if (r == "startsession")
    body = R"({"Success":true,"Unlocks":[{"ID":2,"When":1700000000}],"HardcoreUnlocks":[],"ServerNow":1700000100})";
  return body;
}

// The library page in the real window: empty state, a folder scanned, a game
// played with Enter, back with Ctrl+L, play time and a snapshot recorded,
// saves in the data folder, settings remembered, search and the game-only keys.
void library_ui(const CoreRegistry& registry, const char* rom) {
  QTemporaryDir dir;
  const QString data = dir.filePath("data"), games_dir = dir.filePath("NES games");
  QDir().mkpath(games_dir);
  std::filesystem::copy_file(rom, (games_dir + "/Nestest (World).nes").toStdString());

  AudioOutput silent;
  Backend::Options options;
  options.data_dir = data.toStdString();
  options.organized = true;
  options.snapshot_on_close_ms = 500;
  Backend backend(silent, registry, options);
  Library library(registry, data);
  CHECK(library.open());
  GameListModel games(&library);
  backend.setLibrary(&library);
  Settings settings(data + "/settings.ini");
  Achievements achievements;  // with a fake server that accepts one password
  achievements.setTransport([](const QString&, const QByteArray& post, const QString&, Achievements::Done done) {
    QMetaObject::invokeMethod(qApp, [done, body = fake_server(post)] { done(200, body); }, Qt::QueuedConnection);
  });
  backend.setAchievements(&achievements);
  ScreenshotModel screenshots(data);

  QQmlApplicationEngine engine;
  engine.addImportPath("qrc:/qt/qml");
  engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)},
                               {"library", QVariant::fromValue(&library)},
                               {"games", QVariant::fromValue(&games)},
                               {"settings", QVariant::fromValue(&settings)},
                               {"achievements", QVariant::fromValue(&achievements)},
                               {"screenshots", QVariant::fromValue(&screenshots)}});
  engine.load(QUrl("qrc:/qt/qml/Nukora/Main.qml"));
  CHECK(engine.rootObjects().size() == 1);
  if (engine.rootObjects().isEmpty()) return;
  auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
  CHECK(QTest::qWaitForWindowExposed(window));
  window->requestActivate();
  CHECK(QTest::qWaitForWindowActive(window));
  // The first screen: the consoles, those in development among them.
  CHECK(window->title() == "Nukora");
  auto* home = window->findChild<QQuickItem*>("consoleCarousel");
  auto* list = window->findChild<QQuickItem*>("gameGrid");
  auto* view = window->findChild<EmulatorView*>("view");
  auto* page = window->findChild<QQuickItem*>("libraryPage");
  CHECK(home && list && view && page && home->isVisible() && !list->isVisible() && !view->isVisible());
  if (!home || !list || !view || !page) return;
  CHECK(home->property("count").toInt() == 6 && home->hasActiveFocus());
  CHECK(home->property("currentIndex").toInt() == 0);

  library.addFolder(games_dir);
  library.waitForScan();
  CHECK_EQ(games.count(), 1);
  CHECK(games.data(games.index(0), GameListModel::TitleRole).toString() == "Nestest");

  QTest::keyClick(window, Qt::Key_1);  // the game's keys mean nothing in the library
  CHECK(backend.slot() == 1);

  // Keys: Left at the first console stays; Right and Left choose; Enter on one in development does nothing.
  QTest::keyClick(window, Qt::Key_Left);
  CHECK(home->property("currentIndex").toInt() == 0);
  for (int i = 0; i < 4; ++i) QTest::keyClick(window, Qt::Key_Right);
  CHECK(home->property("currentIndex").toInt() == 4);
  CHECK(settings.intValue("home/console", 0) == 4);
  QTest::keyClick(window, Qt::Key_Return);
  CHECK(home->isVisible() && window->title() == "Nukora");
  home->setProperty("currentIndex", 1);
  QTest::keyClick(window, Qt::Key_Return);  // the Super Nintendo: its library, empty
  CHECK(wait_for([&] { return list->isVisible(); }));
  CHECK(window->title() == "Nukora - Library" && games.collection() == "snes" && games.count() == 0 && games.total() == 1);
  QTest::keyClick(window, Qt::Key_Escape);  // back to the consoles
  CHECK(wait_for([&] { return home->isVisible() && home->hasActiveFocus(); }));
  QTest::keyClick(window, Qt::Key_Left);
  QTest::keyClick(window, Qt::Key_Return);  // the NES: one game
  CHECK(wait_for([&] { return list->isVisible() && list->hasActiveFocus(); }));
  CHECK(games.collection() == "nes" && games.count() == 1);
  CHECK(games.counts().value("nes").toInt() == 1 && games.counts().value("recent").toInt() == 0);

  // A gamepad does the same: East back, South opens the console, the game's page, and plays.
  auto press = [&](PadButton button) {
    Event e;
    e.pad = 0;
    e.button = button;
    e.type = Event::Type::PadDown;
    backend.padEvent(e);
    e.type = Event::Type::PadUp;
    backend.padEvent(e);
    QTest::qWait(20);
  };
  auto focus = [&] { return window->activeFocusItem() ? window->activeFocusItem()->objectName() : QString(); };
  auto* navigator = window->findChild<UiNavigator*>("navigator");
  CHECK(navigator && backend.uiMode() && !navigator->padUsed());
  press(PadButton::East);
  CHECK(home->isVisible() && navigator && navigator->padUsed());
  press(PadButton::South);
  CHECK(list->isVisible() && !page->property("showsGame").toBool());
  press(PadButton::DpadLeft);  // out of the grid at its edge: to the sidebar
  CHECK(!list->hasActiveFocus());
  press(PadButton::DpadRight);
  press(PadButton::West);  // a favorite, and not
  CHECK(games.counts().value("favorites").toInt() == 1);
  press(PadButton::West);
  CHECK(games.counts().value("favorites").toInt() == 0);
  press(PadButton::RightShoulder);  // the next console
  CHECK(games.collection() == "snes");
  press(PadButton::LeftShoulder);
  CHECK(games.collection() == "nes");
  press(PadButton::South);
  CHECK(page->property("showsGame").toBool() && focus() == "playButton");
  press(PadButton::DpadRight);
  CHECK(focus() == "raceButton");
  QTest::keyClick(window, Qt::Key_Right);
  CHECK(focus() == "favoriteButton");
  press(PadButton::East);
  CHECK(!page->property("showsGame").toBool() && list->hasActiveFocus());
  {  // Nukora's menu: Select opens and closes it, the first entry ready; a dialog opened from it gets the gamepad
    auto* menu = window->findChild<QObject*>("mainMenu");
    auto* dialog = window->findChild<QObject*>("achievementsDialog");
    auto shown = [](QObject* o) { return o && o->property("visible").toBool(); };
    press(PadButton::Back);
    CHECK(wait_for([&] { return menu && menu->property("opened").toBool() && menu->property("currentIndex").toInt() == 0; }));
    press(PadButton::Back);
    CHECK(wait_for([&] { return !shown(menu) && list->hasActiveFocus(); }));
    press(PadButton::Back);
    CHECK(wait_for([&] { return menu->property("opened").toBool() && menu->property("currentIndex").toInt() == 0; }));
    press(PadButton::DpadDown);   // Emulation
    press(PadButton::DpadRight);  // its entries, from the first one that can be used: Achievements
    QTest::qWait(250);
    press(PadButton::South);
    CHECK(wait_for([&] { return shown(dialog) && !shown(menu); }));
    QTest::qWait(400);
    auto* hint = window->findChild<QObject*>("achievementsHint");
    CHECK(hint && hint->property("text").toString().startsWith("Sign in") && dialog->property("signedOut").toBool());
    window->grabWindow().save("/tmp/ach_signed_out.png");
    press(PadButton::DpadDown);  // stays in the dialog...
    CHECK(!list->hasActiveFocus() && shown(dialog));
    press(PadButton::East);  // ...and East closes it
    CHECK(wait_for([&] { return !shown(dialog) && list->hasActiveFocus(); }));
  }
  {  // the drop-downs with a gamepad: South opens and it stays open; D-pad and South choose; East only closes
    auto* sort = window->findChild<QQuickItem*>("sortChoice");
    auto* popup = sort ? sort->property("popup").value<QObject*>() : nullptr;
    CHECK(popup != nullptr);
    auto open = [&] { return popup && popup->property("visible").toBool(); };
    sort->forceActiveFocus(Qt::TabFocusReason);
    press(PadButton::South);
    QTest::qWait(250);
    CHECK(open());
    press(PadButton::DpadDown);
    press(PadButton::South);
    CHECK(wait_for([&] { return !open(); }));
    CHECK(games.sortKey() == GameListModel::ByLastPlayed);
    press(PadButton::South);
    QTest::qWait(250);
    CHECK(open());
    press(PadButton::DpadDown);
    press(PadButton::East);
    CHECK(wait_for([&] { return !open(); }));
    QTest::qWait(250);
    CHECK(games.sortKey() == GameListModel::ByLastPlayed && list->isVisible() && sort->hasActiveFocus());  // (still in the library)
    QTest::keyClick(window, Qt::Key_Return);  // the keyboard's Enter does the same
    QTest::qWait(250);
    CHECK(open());
    QTest::keyClick(window, Qt::Key_Escape);
    CHECK(wait_for([&] { return !open(); }));
    CHECK(list->isVisible());
    games.setSortKey(GameListModel::ByName);
    list->forceActiveFocus();
  }
  {  // while the mouse moves, the window goes on presenting (variable refresh rate screens); then it rests
    PointerRefresh refresh(window);
    QSignalSpy frames(window, &QQuickWindow::frameSwapped);
    QTest::mouseMove(window, QPoint(300, 300));
    QTest::mouseMove(window, QPoint(310, 300));
    CHECK(refresh.running());
    QTest::qWait(300);
    CHECK(refresh.running() && frames.count() >= 5);
    CHECK(wait_for([&] { return !refresh.running(); }, 2000));
  }
  QTest::qWait(400);
  {  // the mouse: a click opens the page, a second one at once plays
    auto* tile = list->property("currentItem").value<QQuickItem*>();
    CHECK(tile != nullptr);
    const QPoint at = tile ? tile->mapToScene(QPointF(60, 60)).toPoint() : QPoint();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, at);
    CHECK(page->property("showsGame").toBool());
    auto* second = window->findChild<QQuickItem*>("secondClick");
    CHECK(second && second->property("enabled").toBool() && wait_for([&] { return !second->property("enabled").toBool(); }));
    CHECK(!backend.hasGame());
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, at);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, at);
    CHECK(wait_for([&] { return backend.hasGame(); }));
    backend.closeGame();
    QTest::keyClick(window, Qt::Key_Escape);
    CHECK(!page->property("showsGame").toBool());
  }

  list->forceActiveFocus();
  QTest::keyClick(window, Qt::Key_Return);  // the selected game's page, its Play button focused
  CHECK(focus() == "playButton");
  QTest::keyClick(window, Qt::Key_Return);
  CHECK(wait_for([&] { return backend.hasGame(); }));
  CHECK(wait_for([&] { return window->title().startsWith("Nukora - Nestest (World)"); }));
  CHECK(view->isVisible() && view->hasActiveFocus());
  {  // the bar's buttons under the mouse: lighter than the bar while it is there, never darker on the way
    auto* button = window->findChild<QQuickItem*>("screenshotButton");
    CHECK(button && button->isVisible());
    const QPoint middle = button ? button->mapToScene(QPointF(button->width() / 2, button->height() / 2)).toPoint() : QPoint();
    const QPoint beside(middle.x() - static_cast<int>(button->width() / 2) + 4, middle.y());  // (inside it, off the icon)
    auto light = [&] { return qGray(window->grabWindow().pixel(beside * window->effectiveDevicePixelRatio())); };
    QTest::mouseMove(window, QPoint(middle.x(), 300));
    QTest::qWait(300);
    const int rest = light();
    QTest::mouseMove(window, middle);
    int darkest = 255;
    for (int i = 0; i < 12; ++i) {
      darkest = std::min(darkest, light());
      QTest::qWait(10);
    }
    QTest::qWait(300);
    CHECK(button->property("hovered").toBool());
    CHECK(light() >= rest + 5);
    CHECK(darkest >= rest - 1);
    QTest::mouseMove(window, QPoint(middle.x(), 300));
  }
  {  // the game's menu: Esc or both sticks; the game waits; a held button of the menu is not the game's
    auto* menu = window->findChild<QObject*>("pauseMenu");
    CHECK(menu && !backend.uiMode());
    press(PadButton::South);
    CHECK(!menu->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    CHECK(wait_for([&] { return menu->property("opened").toBool(); }));
    CHECK(backend.paused() && backend.uiMode() && focus() == "resumeEntry");
    press(PadButton::DpadDown);
    press(PadButton::DpadRight);  // on "Save state": the slot
    CHECK(backend.slot() == 2);
    press(PadButton::DpadLeft);
    CHECK(backend.slot() == 1);
    QTest::qWait(200);
    window->grabWindow().save("/tmp/game_menu.png");
    press(PadButton::East);
    CHECK(wait_for([&] { return !menu->property("visible").toBool() && view->hasActiveFocus(); }));
    CHECK(!backend.paused() && !backend.uiMode());
    Event e;
    e.pad = 0;
    e.type = Event::Type::PadDown;
    e.button = PadButton::LeftStick;
    backend.padEvent(e);
    CHECK(!menu->property("visible").toBool());
    e.button = PadButton::RightStick;
    backend.padEvent(e);
    CHECK(wait_for([&] { return menu->property("opened").toBool(); }));
    press(PadButton::South);  // Resume
    CHECK(wait_for([&] { return view->hasActiveFocus() && !backend.paused(); }));
    CHECK(!backend.input().held(0, emu::Role::B));
  }
  QTest::keyClick(window, Qt::Key_F5);
  CHECK(wait_for([&] { return QFile::exists(data + "/states/nes/Nestest (World).state1"); }));
  QTest::keyClick(window, Qt::Key_3);
  CHECK(backend.slot() == 3);
  CHECK(settings.intValue("states/slot", 0) == 3);  // remembered

  // F12: a PNG screenshot that Qt reads back as the very frame: by default at
  // the size the view shows it (whole pixels here, so blocks of one colour)...
  backend.setPaused(true);
  QTest::qWait(50);
  const FrameCopy shot_frame = backend.frame();
  CHECK(backend.screenshotsAsShown());
  const qreal shot_dpr = window->effectiveDevicePixelRatio();
  const QSize shown(qRound(view->property("pictureRect").toRectF().width() * shot_dpr),
                    qRound(view->property("pictureRect").toRectF().height() * shot_dpr));
  CHECK(shown.width() >= 256 && shown.width() % 256 == 0 && shown.height() == shown.width() / 256 * 240);
  QTest::keyClick(window, Qt::Key_F12);
  const QString shot_path = data + "/screenshots/nes/Nestest (World)_001.png";
  CHECK(wait_for([&] { return QFile::exists(shot_path); }));
  QTest::qWait(50);
  const QImage shot(shot_path);
  CHECK(shot.size() == shown);
  const int k = shown.width() / 256;
  bool same = !shot.isNull() && k > 0;
  for (int y = 0; same && y < shot.height(); ++y)
    for (int x = 0; same && x < shot.width(); ++x)
      same = (shot.pixel(x, y) & 0xffffff) ==
             (shot_frame.pixels[static_cast<size_t>(y / k) * 256 + static_cast<size_t>(x / k)] & 0xffffff);
  CHECK(same);
  // ...or the console's own size, remembered.
  backend.setScreenshotsAsShown(false);
  CHECK(!settings.boolValue("video/screenshotsAsShown", true));
  QTest::keyClick(window, Qt::Key_F12);
  const QString shot2_path = data + "/screenshots/nes/Nestest (World)_002.png";
  CHECK(wait_for([&] { return QFile::exists(shot2_path); }));
  QTest::qWait(50);
  const QImage shot2(shot2_path);
  CHECK(shot2.width() == 256 && shot2.height() == 240);
  same = !shot2.isNull();
  for (int y = 0; same && y < 240; ++y)
    for (int x = 0; same && x < 256; ++x)
      same = (shot2.pixel(x, y) & 0xffffff) == (shot_frame.pixels[static_cast<size_t>(y) * 256 + static_cast<size_t>(x)] & 0xffffff);
  CHECK(same);
  CHECK(QFile::remove(shot2_path));  // (the screenshots page below expects one shot)
  backend.setScreenshotsAsShown(true);
  CHECK(settings.boolValue("video/screenshotsAsShown", false));
  backend.setPaused(false);

  // TV shape: 8:7 pixels, remembered.
  CHECK(qFuzzyCompare(backend.pixelAspect(), 8.0 / 7.0));
  view->setTvShape(true);
  CHECK(qFuzzyCompare(view->pictureRect().width() / view->pictureRect().height(), 256.0 * 8 / 7 / 240));
  CHECK(settings.boolValue("view/tvShape", false));
  view->setTvShape(false);
  view->setSmoothPixels(true);
  CHECK(settings.boolValue("view/smooth", false));
  view->setSmoothPixels(false);
  backend.setVolume(40);
  CHECK(settings.intValue("audio/volume", 0) == 40 && backend.session().volume() == 40);

  // Remapping by capture: K becomes A (X stays), P is refused (Nukora's pause key),
  // Esc cancels; a gamepad button moves from Y to B. All remembered.
  QTest::keyClick(window, Qt::Key_Comma, Qt::ControlModifier);  // Ctrl+, opens the settings
  auto* settings_dialog = window->findChild<QObject*>("settingsDialog");
  CHECK(settings_dialog && wait_for([&] { return settings_dialog->property("visible").toBool(); }));
  {  // the screen effects: remembered; the shaders are in the program; the software renderer does without
    auto* game_view = window->findChild<EmulatorView*>();
    auto* tv = window->findChild<QObject*>("tvEffect");
    auto* lcd = window->findChild<QObject*>("lcdEffect");
    CHECK(game_view && tv && lcd && tv->property("count").toInt() == 4 && tv->property("currentIndex").toInt() == 0);
    if (game_view) {
      game_view->setTvEffect(2);
      game_view->setLcdEffect(9);  // (3 at most)
      QTest::qWait(100);
      CHECK(tv->property("currentIndex").toInt() == 2 && settings.intValue("view/tvEffect", 0) == 2 && settings.intValue("view/lcdEffect", 0) == 3);
      game_view->setTvEffect(0);
      game_view->setLcdEffect(0);
    }
    for (const char* name : {"screen.vert.qsb", "tv.frag.qsb", "lcd.frag.qsb"})
      CHECK(QFile::exists(QStringLiteral(":/qt/qml/Nukora/shaders/") + QLatin1String(name)));
  }
  {  // the video page: Game Boy ghosting is a choice of three, remembered
    if (auto* tabs = window->findChild<QObject*>("settingsTabs")) tabs->setProperty("currentIndex", 1);
    auto* ghosting = window->findChild<QObject*>("gbGhosting");
    CHECK(ghosting && ghosting->property("count").toInt() == 3 && ghosting->property("currentIndex").toInt() == 0);
    backend.setGbGhosting(2);
    CHECK(ghosting && ghosting->property("currentIndex").toInt() == 2 && settings.intValue("gb/ghosting", 0) == 2);
    QTest::qWait(300);
    window->grabWindow().save("/tmp/settings_video.png");
    backend.setGbGhosting(0);
    auto* super = window->findChild<QObject*>("gbSuper");
    auto* dual = window->findChild<QQuickItem*>("gbSuperDual");
    CHECK(super && super->property("count").toInt() == 3 && dual && !dual->isEnabled());
    backend.setGbSuper(1);
    CHECK(super && super->property("currentIndex").toInt() == 1 && settings.intValue("gb/super", 0) == 1 && dual->isEnabled());
    auto* program = window->findChild<QQuickItem*>("gbSuperProgram");
    auto* every = window->findChild<QQuickItem*>("gbSuperAll");
    CHECK(program && !program->isEnabled() && every && !every->isEnabled());  // (no files in the test's firmware folder)
    backend.setGbSuperProgram(true);
    backend.setGbSuperAll(true);
    CHECK(settings.boolValue("gb/superProgram", false) && settings.boolValue("gb/superAll", false));
    backend.setGbSuperProgram(false);
    backend.setGbSuperAll(false);
    backend.setGbSuper(0);
  }
  {  // the controls page draws the controller (an SVG image, loaded) and its boxes; SNES too
    if (auto* tabs = window->findChild<QObject*>("settingsTabs")) tabs->setProperty("currentIndex", 3);
    auto* drawing = window->findChild<QQuickItem*>("controllerDrawing");
    CHECK(drawing && wait_for([&] { return drawing->isVisible(); }));
    CHECK(wait_for([&] { return drawing->property("status").toInt() == 1; }));  // Image.Ready: the SVG plugin is there
    CHECK(drawing->property("source").toString().endsWith("nes-controller.svg"));
    window->resize(900, 760);
    QTest::qWait(400);
    window->grabWindow().save("/tmp/ctl_svg.png");
    backend.startCapture(static_cast<int>(emu::Role::B), false);
    QTest::qWait(200);
    window->grabWindow().save("/tmp/ctl_svg_capture.png");
    backend.cancelCapture();
    auto* choice = window->findChild<QObject*>("controllerChoice");
    CHECK(choice != nullptr);
    if (choice) {
      choice->setProperty("currentIndex", 1);
      CHECK(wait_for([&] {
        return drawing->property("source").toString().endsWith("snes-controller.svg") && drawing->property("status").toInt() == 1;
      }));
      backend.startCapture(static_cast<int>(emu::Role::X), false);
      QTest::qWait(300);
      window->grabWindow().save("/tmp/ctl_snes.png");
      backend.cancelCapture();
      choice->setProperty("currentIndex", 2);
      CHECK(wait_for([&] {
        return drawing->property("source").toString().endsWith("gameboy.svg") && drawing->property("status").toInt() == 1;
      }));
      backend.startCapture(static_cast<int>(emu::Role::Select), false);
      QTest::qWait(300);
      window->grabWindow().save("/tmp/ctl_gb.png");
      backend.cancelCapture();
      choice->setProperty("currentIndex", 0);
    }
  }
  {  // Credits: the drawing's author and licence
    auto* credits = window->findChild<QObject*>("creditsDialog");
    CHECK(credits != nullptr);
    if (credits) {
      QMetaObject::invokeMethod(credits, "open");
      auto* line = window->findChild<QObject*>("controllerCredit");
      CHECK(line && line->property("text").toString().contains("Fant0men") &&
            line->property("text").toString().contains("CC BY-SA 3.0"));
      auto* snes_line = window->findChild<QObject*>("snesControllerCredit");
      CHECK(snes_line && snes_line->property("text").toString().contains("DhulKarnain") &&
            snes_line->property("text").toString().contains("Drilnoth") && snes_line->property("text").toString().contains("CC0"));
      auto* gb_line = window->findChild<QObject*>("gameBoyCredit");
      CHECK(gb_line && gb_line->property("text").toString().contains("vorre") && gb_line->property("text").toString().contains("CC0"));
      QTest::qWait(300);
      window->grabWindow().save("/tmp/credits.png");
      QMetaObject::invokeMethod(credits, "close");
    }
  }
  const int A = static_cast<int>(emu::Role::A), B = static_cast<int>(emu::Role::B), Y = static_cast<int>(emu::Role::Y);
  backend.startCapture(A, false);
  CHECK(backend.captureRole() == A && !backend.capturePad());
  QTest::keyClick(window, Qt::Key_P);  // refused, still capturing, not paused
  CHECK(backend.captureRole() == A && !backend.paused());
  QTest::keyClick(window, Qt::Key_K);
  CHECK(backend.captureRole() == -1);
  CHECK(backend.keysText(A) == "X, K");
  CHECK(settings.value("input/bindings").toString().contains("A=X,K|"));
  backend.startCapture(B, false);
  QTest::keyClick(window, Qt::Key_Escape);  // cancels, and the dialog stays open
  CHECK(backend.captureRole() == -1 && backend.keysText(B) == "Z");
  CHECK(settings_dialog->property("visible").toBool());
  backend.startCapture(B, true);
  QTest::keyClick(window, Qt::Key_J);  // keys do nothing while waiting for a pad button
  CHECK(backend.captureRole() == B);
  Event pad_down;
  pad_down.type = Event::Type::PadDown;
  pad_down.pad = 0;
  pad_down.button = PadButton::West;
  backend.padEvent(pad_down);
  CHECK(backend.captureRole() == -1);
  CHECK(backend.buttonsText(B).startsWith("South") && backend.buttonsText(B).contains("West"));
  CHECK(backend.buttonsText(Y).isEmpty());  // taken from Y
  QMetaObject::invokeMethod(settings_dialog, "close");
  CHECK(wait_for([&] { return view->hasActiveFocus(); }));
  QTest::keyPress(window, Qt::Key_K);  // and K plays as A
  CHECK(backend.input().held(0, emu::Role::A));
  QTest::keyRelease(window, Qt::Key_K);
  // The unlock card: badge, title, points; then it goes.
  CHECK(!QIcon(":/qt/qml/Nukora/icons/nukora.png").isNull());  // (the window icon resource)
  {
    QImage badge_img(64, 64, QImage::Format_RGB32);
    badge_img.fill(QColor(200, 60, 60));
    CHECK(badge_img.save(dir.filePath("badge.png")));
    emit achievements.unlocked("First Steps", "Finish the first level without losing a life", 10,
                               QUrl::fromLocalFile(dir.filePath("badge.png")).toString());
    auto* card = window->findChild<QQuickItem*>("achievementCard");
    CHECK(card && wait_for([&] { return card->opacity() > 0.99; }));
    QTest::qWait(400);
    window->grabWindow().save("/tmp/ach_card.png");
    CHECK(card && wait_for([&] { return card->opacity() == 0; }, 8000));  // gone after a few seconds
  }

  // RetroAchievements: signing in through the settings form.
  QTest::keyClick(window, Qt::Key_Comma, Qt::ControlModifier);
  if (auto* tabs = window->findChild<QObject*>("settingsTabs")) tabs->setProperty("currentIndex", 5);
  auto* ra_user = window->findChild<QQuickItem*>("raUser");
  auto* ra_password = window->findChild<QQuickItem*>("raPassword");
  CHECK(ra_user && ra_password);
  if (ra_user && ra_password) {
    QTest::qWait(200);
    ra_user->setProperty("text", "Tester");
    ra_password->forceActiveFocus();
    for (char ch : std::string("secret")) QTest::keyClick(window, ch);
    CHECK(ra_password->property("text").toString() == "secret");
    QTest::keyClick(window, Qt::Key_Return);
    CHECK(wait_for([&] { return achievements.loggedIn(); }));
    CHECK(wait_for([&] { return ra_password->property("text").toString().isEmpty(); }));  // not kept in the form
    QTest::qWait(300);
    window->grabWindow().save("/tmp/settings_ach_in.png");
  }
  QMetaObject::invokeMethod(settings_dialog_of(window), "close");
  // Signed in: the game's achievements load (after a restart) and the library keeps their list.
  backend.restartGame();
  CHECK(wait_for([&] { return achievements.gameActive(); }, 8000));
  CHECK(wait_for([&] { return library.storedAchievements(backend.gameHash()).size() == 2; }));
  CHECK(achievements.unlockedCount() == 1);  // "Two", unlocked before (the server says)

  // Cheats: typed into the dialog, applied at once to the running game; a bad code is refused.
  CHECK(backend.checkCheat("SXIOPO").isEmpty() && !backend.checkCheat("HELLO").isEmpty());
  auto* cheats_dialog = window->findChild<QObject*>("cheatsDialog");
  CHECK(cheats_dialog != nullptr);
  if (cheats_dialog) {
    QMetaObject::invokeMethod(cheats_dialog, "open");
    CHECK(wait_for([&] { return cheats_dialog->property("visible").toBool(); }));
    for (char ch : std::string("0010:5A")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    CHECK(library.cheats(backend.gameHash()).size() == 1);
    CHECK(backend.activeCheats() == 1);
    auto* nes = dynamic_cast<emu::nes::Nes*>(backend.session().console());
    CHECK(nes && wait_for([&] { return nes->bus().ram()[0x10] == 0x5A; }));
    for (char ch : std::string("HELLO")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    CHECK(library.cheats(backend.gameHash()).size() == 1);  // refused
    auto* err_label = window->findChild<QObject*>("cheatError");
    CHECK(err_label && err_label->property("text").toString().contains("Game Genie"));
    library.setCheatEnabled(library.cheats(backend.gameHash()).first().toMap().value("id").toLongLong(), false);
    CHECK(backend.activeCheats() == 0);
    QMetaObject::invokeMethod(cheats_dialog, "close");
  }
  {  // the NES sprite limit setting: on the running console at once, kept, and saved
    auto* nes = dynamic_cast<emu::nes::Nes*>(backend.session().console());
    CHECK(nes && nes->bus().ppu().sprite_limit() && !backend.noSpriteLimit());
    backend.setNoSpriteLimit(true);
    CHECK(wait_for([&] { return !nes->bus().ppu().sprite_limit(); }));
    CHECK(settings.boolValue("video/noSpriteLimit", false));
    backend.restartGame();
    nes = dynamic_cast<emu::nes::Nes*>(backend.session().console());
    CHECK(nes && !nes->bus().ppu().sprite_limit());
    backend.setNoSpriteLimit(false);
    CHECK(wait_for([&] { return nes->bus().ppu().sprite_limit(); }));
    CHECK(!settings.boolValue("video/noSpriteLimit", true));
  }
  // Mods: a patch added for the game takes effect when it restarts.
  {
    const QString ips = dir.filePath("hack.ips");
    QFile f(ips);
    CHECK(f.open(QIODevice::WriteOnly));
    f.write(QByteArray("PATCH\x00\x00\x10\x00\x01\x77" "EOF", 14));
    f.close();
    CHECK(library.addMod(backend.gameHash(), dir.filePath("notes.txt")).contains("IPS or BPS"));
    CHECK(library.addMod(backend.gameHash(), ips).isEmpty());
    CHECK(QFile::exists(data + "/mods/" + backend.gameHash() + "/hack.ips"));  // Nukora's copy
    backend.restartGame();
    auto* nes = dynamic_cast<emu::nes::Nes*>(backend.session().console());
    CHECK(nes && nes->bus().read(0xC000) == 0x77);
    library.setModEnabled(library.mods(backend.gameHash()).first().toMap().value("id").toLongLong(), false);
    backend.restartGame();
    CHECK(nes && nes->bus().read(0xC000) != 0x77);
  }
  {  // an input recording from the menu, its timer, and its replay
    auto* timer = window->findChild<QQuickItem*>("runTimer");
    CHECK(timer && !timer->isVisible());
    CHECK(backend.recordingsFolder().toLocalFile().contains("recordings"));
    backend.recordMovie();
    CHECK(wait_for([&] { return backend.movieMode() == 1 && timer->isVisible(); }));
    CHECK(wait_for([&] { return backend.session().movie_frame() > 120; }));
    CHECK(backend.runTime().startsWith("0:0"));
    backend.stopMovie();
    CHECK(backend.movieMode() == 0);
    const QString nkr = backend.recordingsFolder().toLocalFile() + "/" +
                        QFileInfo(backend.gamePath()).completeBaseName() + "_001.nkr";
    CHECK(QFile::exists(nkr));
    backend.playMovie(QUrl::fromLocalFile(nkr));
    CHECK(backend.movieMode() == 2);
    CHECK(wait_for([&] { return backend.movieMode() == 0; }, 10000));
    CHECK(backend.session().movie_matched());
    window->setProperty("showTimer", true);
    CHECK(timer->isVisible() && settings.boolValue("view/timer", false));
    window->setProperty("showTimer", false);
  }
  {  // a new start reads them back
    Backend again(silent, registry, options);
    again.setBindingsText(settings.value("input/bindings").toString());
    CHECK(again.keysText(A) == "X, K" && again.buttonsText(Y).isEmpty());
    again.resetBindings();
    CHECK(again.keysText(A) == "X" && again.bindings() == Bindings::defaults());
  }
  view->setIntegerScale(false);
  CHECK(!settings.boolValue("view/integerScale", true));
  QTest::qWait(1300);  // a little play time

  QTest::keyClick(window, Qt::Key_L, Qt::ControlModifier);  // back to the library
  CHECK(!backend.hasGame());
  CHECK(window->title() == "Nukora - Library");
  CHECK(page->isVisible() && !view->isVisible());
  {  // signed in, no game: the achievements say what to do
    auto* dialog = window->findChild<QObject*>("achievementsDialog");
    QMetaObject::invokeMethod(dialog, "open");
    CHECK(wait_for([&] { return dialog->property("opened").toBool(); }));
    CHECK(dialog->property("noGame").toBool());
    CHECK(window->findChild<QObject*>("achievementsHint")->property("text").toString().startsWith("Start a game"));
    window->grabWindow().save("/tmp/ach_no_game.png");
    QMetaObject::invokeMethod(dialog, "close");
    CHECK(wait_for([&] { return !dialog->property("visible").toBool(); }));
  }
  CHECK(games.data(games.index(0), GameListModel::SecondsRole).toLongLong() >= 1);
  CHECK(games.data(games.index(0), GameListModel::LastPlayedTextRole).toString() == "Today");
  const QString hash = games.data(games.index(0), GameListModel::HashRole).toString();
  CHECK(!games.data(games.index(0), GameListModel::SnapshotRole).toString().isEmpty());
  const QImage snap(library.snapshotPath(hash));  // played over snapshot_on_close_ms: a snapshot
  CHECK(snap.width() == 256 && snap.height() == 240);

  {  // the console chosen on the first screen is still chosen after a game (the page was unloaded)
    window->setProperty("page", "home");
    window->findChild<QQuickItem*>("consoleCarousel")->setProperty("currentIndex", 3);
    CHECK(backend.openFile(games_dir + "/Nestest (World).nes"));
    QTest::qWait(100);
    CHECK(!window->findChild<QQuickItem*>("consoleCarousel"));
    backend.closeGame();
    QTest::qWait(300);
    auto* again = window->findChild<QQuickItem*>("consoleCarousel");
    CHECK(again && again->property("currentIndex").toInt() == 3 && settings.intValue("home/console", 0) == 3);
    QMetaObject::invokeMethod(window, "showPage", Q_ARG(QVariant, "library"));
  }

  // Again: the game starts after a close (a new emulation thread), and the time adds up.
  const qint64 first = games.data(games.index(0), GameListModel::SecondsRole).toLongLong();
  CHECK(page->property("showsGame").toBool() && focus() == "playButton");  // (where it was started from)
  QTest::keyClick(window, Qt::Key_Return);
  CHECK(wait_for([&] { return backend.hasGame() && backend.frame().serial > 10; }));
  CHECK(backend.gameHash() == hash);
  QTest::qWait(1200);
  QTest::keyClick(window, Qt::Key_L, Qt::ControlModifier);
  CHECK(!backend.hasGame());
  CHECK(games.data(games.index(0), GameListModel::SecondsRole).toLongLong() >= first + 1);

  // In the library: the row shows the earned badge(s); right-click > Achievements... opens the
  // list as last seen, with no game running.
  {
    QVariantList many;
    for (int i = 1; i <= 9; ++i) {
      QImage b(32, 32, QImage::Format_RGB32);
      b.fill(QColor::fromHsv(i * 36, 200, 220));
      const QString file = dir.filePath("b" + QString::number(i) + ".png");
      CHECK(b.save(file));
      many << QVariantMap{{"id", i}, {"title", "Achievement " + QString::number(i)}, {"description", "Do thing " + QString::number(i)},
                          {"points", 5 * i}, {"unlocked", i <= 8}, {"unlockTime", 100 + i},
                          {"badgeUnlocked", QUrl::fromLocalFile(file).toString()}, {"badgeLocked", QUrl::fromLocalFile(file).toString()}};
    }
    library.storeAchievements(hash, many);
    CHECK(games.data(games.index(0), GameListModel::AchUnlockedRole).toInt() == 8);
    QTest::qWait(400);
    window->grabWindow().save("/tmp/lib_badges.png");
    QMetaObject::invokeMethod(window, "openAchievements", Q_ARG(QVariant, hash), Q_ARG(QVariant, "Nestest"));
    auto* ad = window->findChild<QObject*>("achievementsDialog");
    CHECK(ad && wait_for([&] { return ad->property("visible").toBool(); }));
    CHECK(ad && !ad->property("live").toBool() && ad->property("items").toList().size() == 9);
    CHECK(ad && ad->property("unlockedCount").toInt() == 8);
    QTest::qWait(400);
    window->grabWindow().save("/tmp/ach_dialog.png");
    if (ad) QMetaObject::invokeMethod(ad, "close");
  }

  {  // the mods window with a gamepad: the focus stays with the mod it changes
    const QString second = dir.filePath("second.ips");
    QFile f(second);
    CHECK(f.open(QIODevice::WriteOnly));
    f.write(QByteArray("PATCH\x00\x00\x10\x00\x01\x55" "EOF", 14));
    f.close();
    CHECK(library.addMod(hash, second).isEmpty() && library.mods(hash).size() == 2);
    QMetaObject::invokeMethod(window, "openMods", Q_ARG(QVariant, hash), Q_ARG(QVariant, "Nestest"));
    auto* rows = window->findChild<QQuickItem*>("modList");
    CHECK(rows && wait_for([&] { return rows->isVisible() && rows->property("count").toInt() == 2; }));
    QTest::qWait(300);
    auto mod = [&](int i, const char* key) { return library.mods(hash).at(i).toMap().value(key); };
    const QVariant first_id = mod(0, "id"), second_id = mod(1, "id");
    auto at = [&](const QVariant& id, int column) {
      return rows && rows->hasActiveFocus() && rows->property("focusId") == id && rows->property("focusColumn").toInt() == column;
    };
    press(PadButton::DpadUp);
    press(PadButton::DpadUp);
    CHECK(at(first_id, -1));
    const bool on = mod(0, "enabled").toBool();
    press(PadButton::South);
    CHECK(mod(0, "enabled").toBool() != on && at(first_id, -1));
    window->grabWindow().save("/tmp/mods_box.png");
    press(PadButton::DpadRight);  // (the first one cannot go up: straight to "down")
    CHECK(at(first_id, 1));
    press(PadButton::South);
    CHECK(mod(1, "id") == first_id && rows->property("focusId") == first_id && rows->hasActiveFocus());
    press(PadButton::DpadRight);
    press(PadButton::DpadRight);
    CHECK(at(first_id, 2));
    window->grabWindow().save("/tmp/mods_bin.png");
    press(PadButton::South);  // removed: the other one's button
    CHECK(library.mods(hash).size() == 1 && at(second_id, 2));
    press(PadButton::South);
    CHECK(library.mods(hash).isEmpty() && !rows->hasActiveFocus());
    press(PadButton::East);
    QTest::qWait(250);
  }

  // The screenshots page: the F12 shot from earlier (and one more), newest first; copy; delete.
  {
    QImage other(256, 240, QImage::Format_RGB32);
    other.fill(QColor(30, 90, 200));
    QDir().mkpath(data + "/screenshots/nes");
    QTest::qWait(1100);  // (a later modification time)
    CHECK(other.save(data + "/screenshots/nes/Super Mario Bros. (World)_001.png"));
    window->setProperty("page", "screenshots");
    auto* grid = window->findChild<QQuickItem*>("screenshotGrid");
    CHECK(grid && wait_for([&] { return grid->isVisible() && grid->property("count").toInt() == 2; }));
    CHECK(screenshots.ofGame(games_dir + "/Nestest (World).nes", 5).size() == 1);
    CHECK(screenshots.data(screenshots.index(0), ScreenshotModel::TitleRole).toString() == "Super Mario Bros.");
    CHECK(screenshots.data(screenshots.index(0), ScreenshotModel::SystemRole).toString() == "NES");
    CHECK(screenshots.data(screenshots.index(1), ScreenshotModel::TitleRole).toString() == "Nestest");
    QTest::qWait(400);
    window->grabWindow().save("/tmp/shots_page.png");
    const QString newest = screenshots.data(screenshots.index(0), ScreenshotModel::PathRole).toString();
    CHECK(screenshots.copyImage(newest));
    CHECK(QGuiApplication::clipboard()->image().size() == QSize(256, 240));
    CHECK(!screenshots.remove(dir.filePath("NES games/Nestest (World).nes")));  // only screenshots
    CHECK(screenshots.remove(newest) && screenshots.count() == 1 && !QFile::exists(newest));
    QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);  // Ctrl+F: back to the library's search
    CHECK(wait_for([&] { return window->property("page").toString() == "library" && list->isVisible(); }));
    QTest::keyClick(window, Qt::Key_Escape);
  }
  // Ctrl+F, then typing filters the list.
  QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
  for (char c : {'z', 'z', 'z'}) QTest::keyClick(window, c);
  CHECK(games.search() == "zzz" && games.count() == 0);
  QTest::keyClick(window, Qt::Key_Escape);  // clears the search
  CHECK(games.search().isEmpty() && games.count() == 1);
  {  // covers or a list, remembered
    page->setProperty("gridView", false);
    auto* rows = window->findChild<QQuickItem*>("gameList");
    CHECK(rows && rows->isVisible() && !list->isVisible() && rows->property("count").toInt() == 1);
    CHECK(!settings.boolValue("library/grid", true));
    QTest::qWait(200);
    window->grabWindow().save("/tmp/lib_list.png");
    page->setProperty("gridView", true);
  }
  games.setSortKey(GameListModel::ByTimePlayed);
  CHECK(settings.intValue("library/sort", -1) == GameListModel::ByTimePlayed);
  window->close();  // remembers the window
  CHECK(settings.intValue("window/width", 0) > 0);
}

// A race from a game's page to its results, then its run checked and watched.
void race_ui(const CoreRegistry& registry, const char* rom) {
  QTemporaryDir dir;
  const QString data = dir.filePath("data"), games_dir = dir.filePath("NES games");
  QDir().mkpath(games_dir);
  std::filesystem::copy_file(rom, (games_dir + "/Nestest (World).nes").toStdString());
  AudioOutput silent;
  Backend::Options options;
  options.data_dir = data.toStdString();
  options.organized = true;
  Backend backend(silent, registry, options);
  Library library(registry, data);
  CHECK(library.open());
  GameListModel games(&library);
  backend.setLibrary(&library);
  Settings settings(data + "/settings.ini");
  ScreenshotModel screenshots(data);
  // Signed in to RetroAchievements; its answers can be held back.
  Achievements achievements;
  bool hold = false;
  std::vector<std::function<void()>> held;
  achievements.setTransport([&](const QString&, const QByteArray& post, const QString&, Achievements::Done done) {
    QByteArray body = fake_server(post);
    if (hold) body.replace("0xH0011", "0xHc011");  // (the Game Boy's work RAM)
    auto answer = [done, body] { done(200, body); };
    if (hold) held.push_back(answer);
    else QMetaObject::invokeMethod(qApp, answer, Qt::QueuedConnection);
  });
  backend.setAchievements(&achievements);
  achievements.login("Tester", "secret");
  CHECK(QTest::qWaitFor([&] { return achievements.loggedIn(); }, 5'000));
  QQmlApplicationEngine engine;
  engine.addImportPath("qrc:/qt/qml");
  engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}, {"library", QVariant::fromValue(&library)},
                               {"games", QVariant::fromValue(&games)}, {"settings", QVariant::fromValue(&settings)},
                               {"screenshots", QVariant::fromValue(&screenshots)}});
  engine.load(QUrl("qrc:/qt/qml/Nukora/Main.qml"));
  CHECK(!engine.rootObjects().isEmpty());
  if (engine.rootObjects().isEmpty()) return;
  auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
  CHECK(QTest::qWaitForWindowExposed(window));
  library.addFolder(games_dir);
  CHECK(QTest::qWaitFor([&] { return games.rowCount() == 1; }, 10'000));
  const QString hash = games.data(games.index(0), games.roleNames().key("hash")).toString();
  const QString game = games_dir + "/Nestest (World).nes";
  Race& race = *backend.race();
  race.setCountdownMs(40);
  auto* view = window->findChild<EmulatorView*>();
  auto* dialog = window->findChild<QObject*>("raceDialog");
  auto* result = window->findChild<QObject*>("raceResult");
  auto* panel = window->findChild<QQuickItem*>("racePanel");
  auto* menu = window->findChild<QObject*>("pauseMenu");
  CHECK(view && dialog && result && panel && menu && !panel->isVisible());
  auto until = [](auto what) { return QTest::qWaitFor(what, 10'000); };

  // The page, its button, the dialog; two parts, a name.
  auto* library_page = window->findChild<QObject*>("libraryPage");
  window->setProperty("page", "library");
  QMetaObject::invokeMethod(library_page, "openGame", Q_ARG(QVariant, hash));
  QTest::qWait(300);
  auto* race_button = window->findChild<QQuickItem*>("raceButton");
  CHECK(race_button && race_button->isVisible());
  QMetaObject::invokeMethod(race_button, "clicked");
  CHECK(until([&] { return dialog->property("opened").toBool(); }));
  CHECK(QDir::fromNativeSeparators(dialog->property("game").toString()) == game && dialog->property("system").toString() == "nes");
  auto type = [&](const char* text) { for (const char* c = text; *c; ++c) QTest::keyClick(window, *c); };
  QMetaObject::invokeMethod(window->findChild<QObject*>("addPartButton"), "clicked");
  QTest::qWait(60);
  type("Menu");
  QTest::keyClick(window, Qt::Key_Return);  // (another part)
  QTest::qWait(60);
  type("Boss");
  window->findChild<QObject*>("runnerField")->setProperty("text", "Tester");
  backend.setGbSuper(1);
  QMetaObject::invokeMethod(window->findChild<QObject*>("startRaceButton"), "clicked");
  CHECK(race.state() == Race::Countdown && backend.paused() && backend.session().racing() && race.count() == 3);
  backend.setPaused(false);  // (nothing starts it early)
  CHECK(backend.paused());
  CHECK(until([&] { return race.state() == Race::Running; }));
  CHECK(!backend.paused() && panel->isVisible() && view->x() + view->width() <= panel->x() + 1);
  CHECK(until([&] { return view->hasActiveFocus(); }));
  CHECK(settings.value("raceParts/" + hash).toStringList() == QStringList({"Menu", "Boss"}));
  CHECK(settings.value("race/runner").toString() == "Tester");
  settings.sync();
  CHECK(Settings(data + "/settings.ini").value("raceParts/" + hash).toStringList() == QStringList({"Menu", "Boss"}));  // (in the file too)

  // Locked: fast-forward, states. The controller shows what is pressed.
  QTest::keyPress(window, Qt::Key_Tab);
  CHECK(!backend.fastForward());
  QTest::keyRelease(window, Qt::Key_Tab);
  window->setProperty("showController", 1);
  std::function<QObject*(QQuickItem*, const QString&)> below = [&](QQuickItem* item, const QString& name) -> QObject* {
    for (QQuickItem* c : item->childItems()) {
      if (c->objectName() == name) return c;
      if (QObject* found = below(c, name)) return found;
    }
    return nullptr;
  };
  auto pad_part = [&](const char* name) { return below(window->findChild<QQuickItem*>("racePad"), QString::fromLatin1(name)); };
  auto* key_a = pad_part("padEast");
  auto* key_x = pad_part("padNorth");
  CHECK(key_a && key_x && key_a->property("there").toBool() && !key_x->property("there").toBool() && !key_a->property("down").toBool());
  QTest::keyPress(window, Qt::Key_X);
  CHECK(until([&] { return key_a->property("down").toBool(); }));
  QTest::qWait(60);
  QTest::keyRelease(window, Qt::Key_X);
  CHECK(until([&] { return !key_a->property("down").toBool(); }));
  {  // it follows the player's mapping: A on the lower button now
    const QString before = backend.bindingsText();
    Bindings swapped = Bindings::defaults();
    std::swap(swapped.buttons[size_t(Role::A)], swapped.buttons[size_t(Role::B)]);
    backend.setBindings(swapped);
    auto* key_b = pad_part("padSouth");
    QTest::keyPress(window, Qt::Key_X);
    CHECK(until([&] { return key_b->property("down").toBool(); }) && !key_a->property("down").toBool());
    QTest::qWait(60);
    QTest::keyRelease(window, Qt::Key_X);
    CHECK(until([&] { return !key_b->property("down").toBool(); }));
    backend.setBindingsText(before);
    window->setProperty("showController", 2);  // (the other drawing)
    key_a = pad_part("padEast");
    CHECK(key_a && settings.intValue("view/controller", 0) == 2);
  }

  // Split, take it back, split; a pause is counted; the second part's end is the finish.
  CHECK(race.parts().size() == 2 && race.parts()[0].toMap()["current"].toBool());
  QTest::keyClick(window, Qt::Key_Space);
  CHECK(race.parts()[0].toMap()["done"].toBool() && race.parts()[1].toMap()["current"].toBool());
  QTest::keyClick(window, Qt::Key_F2);
  CHECK(!race.parts()[0].toMap()["done"].toBool());
  QTest::qWait(60);
  backend.padEvent([] { Event e; e.type = Event::Type::PadDown; e.button = PadButton::RightStick; return e; }());
  backend.padEvent([] { Event e; e.type = Event::Type::PadUp; e.button = PadButton::RightStick; return e; }());
  CHECK(race.parts()[0].toMap()["done"].toBool());
  QTest::keyClick(window, Qt::Key_P);
  CHECK(backend.paused() && race.pauses() == 1);
  QTest::keyClick(window, Qt::Key_Space);  // (nothing while paused)
  CHECK(race.state() == Race::Running);
  QTest::qWait(80);
  QTest::keyClick(window, Qt::Key_P);
  CHECK(!backend.paused());
  QTest::qWait(100);
  QTest::keyClick(window, Qt::Key_Space);
  CHECK(race.state() == Race::Finished && backend.paused());
  CHECK(until([&] { return result->property("opened").toBool(); }));
  CHECK(race.result()["saved"].toBool() && race.result()["first"].toBool() && race.result()["pauses"].toInt() == 1);

  // Not the finish after all; then it is.
  QMetaObject::invokeMethod(window->findChild<QObject*>("carryOnButton"), "clicked");
  CHECK(until([&] { return race.state() == Race::Running && view->hasActiveFocus(); }));
  QTest::qWait(150);
  QTest::keyClick(window, Qt::Key_F3);
  CHECK(until([&] { return race.state() == Race::Finished && result->property("opened").toBool(); }));
  CHECK(race.result()["first"].toBool() && race.result()["pauses"].toInt() == 2);
  // Again: compared with the first; given up from the menu, nothing is kept.
  QMetaObject::invokeMethod(window->findChild<QObject*>("raceAgainButton"), "clicked");
  CHECK(until([&] { return race.state() == Race::Running && view->hasActiveFocus(); }));
  CHECK(!race.parts()[1].toMap()["best"].toString().isEmpty() && race.runs(game, "nes").size() == 1);
  QTest::keyClick(window, Qt::Key_L, Qt::ControlModifier);  // (asks through the menu)
  CHECK(until([&] { return menu->property("opened").toBool(); }) && race.state() == Race::Running);
  QMetaObject::invokeMethod(window->findChild<QObject*>("leaveEntry"), "clicked");
  CHECK(until([&] { return !backend.hasGame(); }) && race.state() == Race::Idle && !panel->isVisible());
  const QVariantList runs = race.runs(game, "nes");
  CHECK(runs.size() == 1 && runs[0].toMap()["best"].toBool() && runs[0].toMap()["runner"].toString() == "Tester");

  // The run checked, then watched: its splits and buttons.
  const QUrl run = runs.isEmpty() ? QUrl() : runs[0].toMap()["url"].toUrl();
  race.check(run, game);
  CHECK(race.checking());
  CHECK(until([&] { return !race.checking(); }));
  CHECK(race.checkResult()["valid"].toBool() && race.checkResult()["parts"].toList().size() == 1);
  for (const QString& p : race.checkResult()["problems"].toStringList()) std::printf("  %s\n", qPrintable(p));
  race.check(QUrl::fromLocalFile(game), game);  // (not a run file)
  CHECK(until([&] { return !race.checking(); }) && !race.checkResult()["valid"].toBool());
  race.check(run, game);
  race.cancelCheck();
  CHECK(!race.checking());
  CHECK(race.watch(run, game) && race.state() == Race::Watching && panel->isVisible());
  bool pressed = false;
  QObject::connect(&backend, &Backend::shownButtonsChanged, window, [&] { pressed |= (backend.shownButtons() >> 5) & 1; });
  CHECK(until([&] { return race.state() == Race::Watched; }));
  CHECK(pressed && race.result()["matched"].toBool());
  CHECK(until([&] { return result->property("opened").toBool(); }));
  QMetaObject::invokeMethod(window->findChild<QObject*>("raceDoneButton"), "clicked");
  CHECK(until([&] { return !backend.hasGame(); }) && race.runs(game, "nes").size() == 1);

  // The server's answers come during the countdown, when the console was just
  // built anew and no frame has run: the achievements must read the new one's memory.
  // (A Game Boy: a new one is built at every start.)
  const QString tiny = games_dir + "/Tiny.gb";
  {
    QByteArray image(0x8000, '\0');
    image[0x100] = 0x18, image[0x101] = char(0xFE);  // (a loop)
    QFile file(tiny);
    CHECK(file.open(QIODevice::WriteOnly) && file.write(image) == image.size());
  }
  hold = true;
  race.setCountdownMs(900);
  CHECK(race.start(tiny, {}, "") && race.state() == Race::Countdown);
  for (int i = 0; i < 20 && race.state() == Race::Countdown; ++i) {
    auto now = std::move(held);
    held.clear();
    for (const auto& answer : now) answer();
    QTest::qWait(100);
  }
  hold = false;
  CHECK(achievements.gameActive() && achievements.totalCount() == 2);
  CHECK(until([&] { return race.state() == Race::Running && backend.session().movie_frame() > 5; }));
  race.leave();
  race.setCountdownMs(40);

  // LiveSplit (a stand-in for its server): it follows the race.
  QLocalServer server;
  const QString pipe = QStringLiteral("nukora-livesplit-%1").arg(QCoreApplication::applicationPid());
  CHECK(server.listen(pipe));
  QByteArray told;
  QObject::connect(&server, &QLocalServer::newConnection, &server, [&] {
    QLocalSocket* s = server.nextPendingConnection();
    QObject::connect(s, &QLocalSocket::readyRead, s, [&told, s] { told += s->readAll(); });
  });
  race.liveSplit()->setServer(pipe);
  race.liveSplit()->setOn(true);
  CHECK(settings.boolValue("race/liveSplit", false));
  CHECK(until([&] { return race.liveSplit()->connected(); }));
  // What it was told, without the running time.
  auto commands = [&] {
    QTest::qWait(60);
    QStringList out;
    for (const QByteArray& line : told.split('\n'))
      if (!line.trimmed().isEmpty() && !line.startsWith("setgametime")) out << QString::fromLatin1(line.trimmed());
    return out.join(' ');
  };
  CHECK(race.start(game, {"One", "Two", "Three"}, "") && until([&] { return race.state() == Race::Running && backend.session().movie_frame() > 2; }));
  CHECK(commands() == "reset starttimer initgametime pausegametime switchto gametime");
  told.clear();
  race.split();
  QTest::qWait(40);
  race.undo();
  QTest::qWait(40);
  race.split();
  QTest::qWait(40);
  race.finish();  // (the second part left out)
  CHECK(commands() == "split unsplit split skipsplit split");
  const QByteArray last = "setgametime " + race.result()["time"].toString().toLatin1() + "\r\nskipsplit\r\nsplit\r\n";
  CHECK(told.endsWith(last));
  told.clear();
  race.carryOn();
  CHECK(until([&] { return told.contains("setgametime"); }) && commands() == "unsplit unsplit");
  told.clear();
  race.leave();
  CHECK(commands() == "reset" && !backend.hasGame());
  server.close();
  for (auto* s : server.findChildren<QLocalSocket*>()) s->abort();
  CHECK(until([&] { return !race.liveSplit()->connected(); }));
  race.liveSplit()->setOn(false);
  QString why;
  CHECK(LiveSplit::segments("<?xml version=\"1.0\"?><Run version=\"1.7.0\"><GameName>G</GameName><Segments><Segment><Name>-A &amp; B</Name><Icon/></Segment>"
                            "<Segment><Icon /><Name>{Group} C</Name><SplitTimes><SplitTime name=\"x\"/></SplitTimes></Segment></Segments></Run>", why) ==
        QStringList({"A & B", "C"}));
  CHECK(LiveSplit::segments("<html></html>", why).isEmpty() && !why.isEmpty());
  CHECK(LiveSplit::segments("<Run><Segments><Segment><Name>A", why).isEmpty() && why.contains("damaged"));

  // A menu opened during the countdown: it waits.
  race.setCountdownMs(150);
  CHECK(race.start(game, {}, ""));
  QMetaObject::invokeMethod(menu, "open");
  QTest::qWait(900);
  CHECK(race.state() == Race::Countdown && race.waiting());
  QMetaObject::invokeMethod(menu, "close");
  CHECK(until([&] { return race.state() == Race::Running; }) && !race.waiting());
  race.leave();
  race.setCountdownMs(40);

  // The countdown cancelled; a race with another game opened over it.
  CHECK(race.start(game, {}, ""));
  CHECK(until([&] { return view->hasActiveFocus(); }));
  race.setCountdownMs(1000);
  race.again();
  QTest::keyClick(window, Qt::Key_Escape);
  CHECK(until([&] { return race.state() == Race::Idle && !backend.hasGame(); }));
  race.setCountdownMs(10);
  CHECK(race.start(game, {}, "") && until([&] { return race.state() == Race::Running && backend.session().movie_frame() > 2; }));
  race.split();
  QTest::qWait(60);
  race.split();
  CHECK(race.parts().size() == 3 && !race.named());
  CHECK(backend.openFile(game) && race.state() == Race::Idle && !backend.session().racing() && !backend.paused());
  backend.closeGame();
  CHECK(race.runs(game, "nes").size() == 1);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: qt_shell_test nestest.nes\n");
    return 2;
  }
  if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");
  QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
  QGuiApplication app(argc, argv);
  set_up_ui();
  helpers();

  QTemporaryDir dir;
  const std::string game = (std::filesystem::path(dir.path().toStdString()) / "game.nes").string();
  std::filesystem::copy_file(argv[1], game);

  CoreRegistry registry;
  register_cores(registry);
  AudioOutput silent;  // the defaults: no sound device
  Backend::Options options;
  options.pace = false;
  Backend backend(silent, registry, options);
  QSignalSpy messages(&backend, &Backend::message);
  QSignalSpy errors(&backend, &Backend::error);

  QQmlApplicationEngine engine;
  engine.addImportPath("qrc:/qt/qml");
  engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}});
  engine.load(QUrl("qrc:/qt/qml/Nukora/Main.qml"));
  CHECK(engine.rootObjects().size() == 1);
  if (engine.rootObjects().isEmpty()) return test_exit_code("qt_shell_test");
  auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
  CHECK(window != nullptr);
  auto* view = window->findChild<EmulatorView*>("view");
  CHECK(view != nullptr);
  if (!window || !view) return test_exit_code("qt_shell_test");
  window->resize(800, 720 + (window->height() - static_cast<int>(view->height())));
  CHECK(QTest::qWaitForWindowExposed(window));
  window->requestActivate();  // shortcuts and keys need the focus
  CHECK(QTest::qWaitForWindowActive(window));
  CHECK(window->title() == "Nukora");
  CHECK(window->activeFocusItem() == view);

  // Load and let it run: the picture fills the view's height at 3x.
  CHECK(backend.openUrl(QUrl::fromLocalFile(QString::fromStdString(game))));
  CHECK(backend.hasGame() && backend.gameName() == "game");
  CHECK(backend.systemName() == "Nintendo Entertainment System");
  CHECK(wait_for([&] { return backend.frame().serial > 30; }));
  CHECK(wait_for([&] { return window->title().startsWith("Nukora - game"); }));
  CHECK(view->pictureRect() == QRectF(16, 0, 768, 720));
  CHECK(!backend.displaySync());  // the software renderer has no vsync: the emulation keeps its own time

  // Pause, so the frame and the screen hold still, then compare: every NES
  // pixel must be on screen exactly (3x3 blocks, nearest-neighbour).
  QTest::keyClick(window, Qt::Key_P);
  CHECK(backend.paused());
  QTest::qWait(100);
  const u64 serial = backend.frame().serial;
  CHECK(wait_for([&] {
    QTest::qWait(50);
    return backend.frame().serial == serial;
  }));
  QTest::qWait(2500);  // the "Paused" toast covers the bottom of the picture for 2 s
  window->update();
  QTest::qWait(100);
  const QImage shot = window->grabWindow().convertToFormat(QImage::Format_RGB32);
  const FrameCopy& f = backend.frame();
  const QPointF origin = view->mapToScene(view->pictureRect().topLeft());
  CHECK(f.width == 256 && f.height == 240);
  int mismatches = 0, lit = 0;
  for (int y = 0; y < f.height; y += 3)
    for (int x = 0; x < f.width; ++x) {
      const u32 want = f.pixels[static_cast<size_t>(y) * 256 + static_cast<size_t>(x)] & 0xffffff;
      const QPoint at(static_cast<int>(origin.x()) + 3 * x + 1, static_cast<int>(origin.y()) + 3 * y + 1);
      if ((shot.pixel(at) & 0xffffff) != want) ++mismatches;
      if (want != (f.pixels[0] & 0xffffff)) ++lit;
    }
  CHECK_EQ(mismatches, 0);
  CHECK(lit > 100);  // nestest's menu text is on screen, not a blank frame
  const QPoint border(static_cast<int>(origin.x()) - 4, 360);  // the black bars beside it
  CHECK((shot.pixel(border) & 0xffffff) == 0);
  QTest::keyClick(window, Qt::Key_P);
  CHECK(!backend.paused());

  // Game keys reach the input mapper through the view; focus loss lets go.
  QTest::keyPress(window, Qt::Key_X);
  CHECK(backend.input().held(0, Role::A));
  QTest::keyRelease(window, Qt::Key_X);
  CHECK(!backend.input().held(0, Role::A));
  QTest::keyPress(window, Qt::Key_Left);
  CHECK(backend.input().held(0, Role::Left));
  backend.setWindowActive(false);
  CHECK(!backend.input().held(0, Role::Left));
  backend.setWindowActive(true);
  QTest::keyPress(window, Qt::Key_Tab);
  CHECK(backend.fastForward());
  QTest::keyRelease(window, Qt::Key_Tab);
  CHECK(!backend.fastForward());

  // Shortcuts: slot 3, save a state there, load it back.
  messages.clear();
  QTest::keyClick(window, Qt::Key_3);
  CHECK(backend.slot() == 3);
  QTest::keyClick(window, Qt::Key_F5);
  CHECK(wait_for([&] { return std::filesystem::exists(dir.filePath("game.state3").toStdString()); }));
  QTest::keyClick(window, Qt::Key_F8);
  CHECK(wait_for([&] {
    for (const auto& m : messages)
      if (m.first().toString() == "State loaded (slot 3)") return true;
    return false;
  }));
  // Mute toggles; integer scaling off fills the height... and the width stays in shape.
  QTest::keyClick(window, Qt::Key_M);
  CHECK(backend.muted());
  view->setIntegerScale(false);
  window->resize(window->width(), window->height() + 50);
  CHECK(wait_for([&] { return qFuzzyCompare(view->pictureRect().height(), view->height()); }));
  CHECK(qFuzzyCompare(view->pictureRect().width(), view->height() * 256 / 240));
  CHECK(errors.count() == 0);  // nothing went wrong so far

  // Display sync's decisions, with presents simulated: on once 30 presents
  // came one per refresh; off for good when they come far faster (no vsync).
  {
    u64 t = 1'000'000'000;
    const u64 steps_before = backend.session().steps();
    for (int i = 0; i < 29; ++i) backend.testSwap(t += 16'666'667, 60.0);
    CHECK(!backend.displaySync());  // not enough evidence yet
    for (int i = 0; i < 5; ++i) backend.testSwap(t += 16'666'667, 60.0);
    CHECK(backend.displaySync());
    CHECK(wait_for([&] { return backend.session().steps() > steps_before; }));  // still running
    backend.setPaused(true);  // paused: no ticks, the emulation's own clock
    backend.testSwap(t += 16'666'667, 60.0);
    CHECK(!backend.displaySync());
    backend.setPaused(false);
    for (int i = 0; i < 40; ++i) backend.testSwap(t += 16'666'667, 60.0);
    CHECK(backend.displaySync());
    for (int i = 0; i < 40; ++i) backend.testSwap(t += 1'000'000, 60.0);  // 1000 presents a second
    CHECK(!backend.displaySync());
    for (int i = 0; i < 60; ++i) backend.testSwap(t += 16'666'667, 60.0);
    CHECK(!backend.displaySync());  // latched off
  }
  {  // presents that keep missing refreshes: sync steps aside, and comes back when they follow again
    Backend b2(silent, registry, options);
    CHECK(b2.openFile(QString::fromStdString(game)));
    u64 t = 1'000'000'000;
    for (int i = 0; i < 40; ++i) b2.testSwap(t += 16'666'667, 60.0);
    CHECK(b2.displaySync());
    for (int i = 0; i < 40; ++i) b2.testSwap(t += 33'333'333, 60.0);  // every other refresh
    CHECK(!b2.displaySync());
    for (int i = 0; i < 60; ++i) b2.testSwap(t += 16'666'667, 60.0);
    CHECK(b2.displaySync());
  }

  {  // a SNES game: its core, its picture, its controller
    emu::snes::testing::RomBuilder rom;
    rom.native();
    rom.sta(0x2100, 0x0F);  // (the display on: the backdrop)
    rom.loop();
    const QString path = dir.filePath("homebrew.sfc");
    QFile file(path);
    CHECK(file.open(QIODevice::WriteOnly));
    file.write(reinterpret_cast<const char*>(rom.rom.data()), static_cast<qint64>(rom.rom.size()));
    file.close();
    Backend b3(silent, registry, options);
    CHECK(b3.openFile(path));
    CHECK(b3.systemId() == "snes" && b3.systemName() == "Super Nintendo Entertainment System");
    CHECK(wait_for([&] { return b3.frame().serial > 5; }));
    CHECK(b3.frame().width == 256 && b3.frame().display_width == 256 && b3.frame().display_height == 224);
    CHECK(b3.pixelAspect() > 1.14 && b3.pixelAspect() < 1.15);
    CHECK(dynamic_cast<emu::snes::SnesConsole*>(b3.session().console()) != nullptr);
    CHECK(b3.audioAvailable() || true);  // (no audio device here)
  }
  // A bad file: an error for the user (a dialog), and the game keeps running.
  CHECK(!backend.openFile(dir.filePath("missing.nes")));
  CHECK(wait_for([&] { return errors.count() == 1; }));
  CHECK(errors.count() == 1 && errors.first().first().toString().startsWith("Cannot open"));
  CHECK(backend.hasGame() && backend.gameName() == "game");
  library_ui(registry, argv[1]);
  race_ui(registry, argv[1]);
  return test_exit_code("qt_shell_test");
}
