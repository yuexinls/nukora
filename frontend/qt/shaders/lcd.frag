// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.
#version 440
// A Game Boy's screen: every pixel its own little square, with thin lines
// between them. On the first Game Boys those lines show the panel behind (its
// lightest shade), and dark pixels cast a faint shadow on it; on the Color
// they are dark, and each pixel is a red, a green and a blue stripe. All of it
// is averaged over each screen pixel, so it stays even at any size.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform Block {
  mat4 to_clip;
  vec4 source;  // the picture's width, height; its width in the console's dots; opacity
  vec4 target;  // the size on the screen in pixels; -; -
  vec4 look;    // the lines' width in dots; how much they show; the stripes; the shadow
  vec4 more;    // the gain; -; -; -
  vec4 back;    // the panel behind (first Game Boys); w: 1 for the Color
};
layout(binding = 1) uniform sampler2D picture;

// How much of [p - w/2, p + w/2] is inside [from, to) of its dot.
float filled(float p, float from, float to) { return floor(p) * (to - from) + clamp(fract(p) - from, 0.0, to - from); }
float cover(float p, float w, float from, float to) {
  return clamp((filled(p + w * 0.5, from, to) - filled(p - w * 0.5, from, to)) / w, 0.0, 1.0);
}

vec3 pixel(vec2 at) {  // the picture's pixels, sharp but for the screen pixels they share
  vec2 per = target.xy / source.xy;
  vec2 base = floor(at - 0.5);
  vec2 f = clamp((at - 0.5 - base - 0.5) * per + 0.5, 0.0, 1.0);
  return texture(picture, clamp((base + 0.5 + f) / source.xy, vec2(0.0), vec2(1.0))).rgb;
}

void main() {
  vec2 at = uv * source.xy;
  vec2 w = source.xy / target.xy;
  vec3 c = pixel(at);
  float room = clamp(1.0 / max(w.x, w.y) - 1.5, 0.0, 1.0);  // (under 2.5 screen pixels a dot, the lines fade away)
  float square = cover(at.x, w.x, 0.0, 1.0 - look.x) * cover(at.y, w.y, 0.0, 1.0 - look.x);
  float gap = (1.0 - square) * look.y * room;
  if (back.w < 0.5) {
    vec3 behind = back.rgb;
    if (look.w > 0.0) {
      vec3 s = texture(picture, clamp((at - vec2(0.3, 0.3)) / source.xy, vec2(0.0), vec2(1.0))).rgb;
      float dark = clamp(dot(back.rgb - s, vec3(0.333)), 0.0, 1.0);
      float self = clamp(dot(back.rgb - c, vec3(0.333)), 0.0, 1.0);
      behind *= 1.0 - look.w * dark * room;
      c *= 1.0 - look.w * max(dark - self, 0.0) * room;
    }
    c = mix(c, behind, gap);
  } else {
    float t = (1.0 - look.x) / 3.0;  // (the stripes share the lit part, so that the colours keep their balance)
    vec3 stripes = vec3(cover(at.x, w.x, 0.0, t), cover(at.x, w.x, t, 2.0 * t), cover(at.x, w.x, 2.0 * t, 3.0 * t)) / t;
    vec3 lit = pow(c, vec3(2.2)) * mix(vec3(1.0), stripes, look.z * room) * (1.0 - gap) * more.x;
    c = pow(clamp(lit, 0.0, 1.0), vec3(1.0 / 2.2));
  }
  color = vec4(c * source.w, source.w);
}
