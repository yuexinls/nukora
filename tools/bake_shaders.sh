#!/bin/sh
# Copyright (c) 2026 Nukora
# This Source Code Form is subject to the terms of the
# Mozilla Public License, v. 2.0.
# If a copy of the MPL was not distributed with this file,
# You can obtain one at https://mozilla.org/MPL/2.0/.
# Rebuilds frontend/qt/shaders/*.qsb after a change to a shader, with Qt's
# shader baker (qsb: Qt's "Qt Shader Tools" module, or PySide6's qsb). The
# results are kept in the repository so that building Nukora does not need it.
# (--qsbversion 64: readable from Qt 6.4 on.)   tools/bake_shaders.sh [path to qsb]
cd "$(dirname "$0")/../frontend/qt/shaders" || exit 1
QSB=${1:-qsb}
for f in screen.vert tv.frag lcd.frag; do
  batch=
  [ "$f" = screen.vert ] && batch=-b  # (Qt Quick's scene graph asks for this variant)
  "$QSB" $batch --qsbversion 64 --glsl "100 es,120,150" --hlsl 50 --msl 12 -o "$f.qsb" "$f" || exit 1
done
