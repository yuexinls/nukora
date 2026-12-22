// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "frontend/qt/ui_setup.h"

#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQuickStyle>

namespace emu::frontend {

void set_up_ui() {
  QQuickStyle::setStyle("NukoraStyle");  // (what it lacks comes from Qt's Basic style)
  for (const char* file : {"Inter-Regular", "Inter-Medium", "Inter-SemiBold", "Manrope-SemiBold", "Manrope-Bold"})
    if (QFontDatabase::addApplicationFont(QString(":/qt/qml/NukoraStyle/fonts/%1.ttf").arg(file)) < 0)
      qWarning("font %s could not be loaded", file);
  QFont font("Inter");
  font.setPixelSize(14);
  QGuiApplication::setFont(font);
}

}  // namespace emu::frontend
