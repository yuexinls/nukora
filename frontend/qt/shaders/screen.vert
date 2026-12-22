// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.
#version 440
// The game picture's rectangle (see screen_effect.h).
layout(location = 0) in vec4 position;
layout(location = 1) in vec2 texcoord;
layout(location = 0) out vec2 uv;
layout(std140, binding = 0) uniform Block {
  mat4 to_clip;
  vec4 source;
  vec4 target;
  vec4 look;
  vec4 more;
  vec4 back;
};
void main() {
  uv = texcoord;
  gl_Position = to_clip * position;
}
