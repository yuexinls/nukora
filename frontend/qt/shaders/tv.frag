// Copyright (c) 2026 Nukora
// This Source Code Form is subject to the terms of the
// Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.
#version 440
// A tube TV. The signal: each line's colours smeared along it (colour more
// than brightness, as over a composite cable). The tube: a beam per line,
// wider where it is brighter, so bright areas close up and dark ones show the
// gaps; the red, green and blue stripes of the mask; a little glow; and, for
// the strong look, a curved glass with dark corners. Light is added up as
// light (linear), and each line gives as much of it whatever its shape.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform Block {
  mat4 to_clip;
  vec4 source;  // the picture's width, height; its width in the console's dots; opacity
  vec4 target;  // the size on the screen in pixels; a mask stripe's width; pixels per line
  vec4 look;    // the beam's sharpness for white and for black; the mask; the brightness blur in dots
  vec4 more;    // the colour blur in dots; the glow; the curve; the gain
  vec4 back;
};
layout(binding = 1) uniform sampler2D picture;

const mat3 kToYiq = mat3(0.299, 0.596, 0.211, 0.587, -0.274, -0.523, 0.114, -0.322, 0.312);
const mat3 kToRgb = mat3(1.0, 1.0, 1.0, 0.956, -0.272, -1.106, 0.621, -0.647, 1.703);

vec3 light(vec3 c) { return pow(clamp(c, 0.0, 1.0), vec3(2.4)); }

// A line's light at x (in the picture's pixels); none above the first and below
// the last. (No early return: Direct3D wants texture reads outside such branches.)
vec3 line_at(float x, float row) {
  float there = step(-0.5, row) * step(row, source.y - 0.5);
  float per_dot = source.x / source.z;  // (2 in the SNES's 512-wide modes: they blend, as they did)
  float centre = floor(x) + 0.5;
  float y = 0.0;
  vec2 iq = vec2(0.0);
  float wy = 0.0;
  float wc = 0.0;
  for (int i = -4; i <= 4; ++i) {
    float at = centre + float(i);
    vec3 s = kToYiq * texture(picture, vec2(clamp(at, 0.5, source.x - 0.5) / source.x, (row + 0.5) / source.y)).rgb;
    float d = (at - x) / per_dot;
    float a = exp(-0.5 * d * d / (look.w * look.w));
    float b = exp(-0.5 * d * d / (more.x * more.x));
    y += a * s.x;
    iq += b * s.yz;
    wy += a;
    wc += b;
  }
  return light(kToRgb * vec3(y / wy, iq / wc)) * there;
}

vec3 beam(vec3 c, float distance) {
  vec3 e = mix(vec3(look.y), vec3(look.x), sqrt(c));
  float near = max(1.0 - distance * distance, 0.0001);
  vec3 shape = pow(vec3(near), e) * sqrt(e + 0.75) / 1.7725;  // (the same light for every width)
  return c * mix(vec3(max(1.0 - distance, 0.0)), shape, clamp((target.w - 1.5) / 1.5, 0.0, 1.0));  // (no room for lines: none)
}

void main() {
  vec2 p = uv;
  float edge = 1.0;
  if (more.z > 0.0) {  // the glass
    vec2 c = uv * 2.0 - 1.0;
    c *= 1.0 + more.z * vec2(c.y * c.y, c.x * c.x * 1.3);
    p = c * 0.5 + 0.5;
    vec2 inside = (0.5 - abs(p - 0.5)) * target.xy;
    float corner = 0.035 * target.y;
    vec2 q = max(corner - inside, 0.0);
    edge = clamp(corner - length(q) + 0.5, 0.0, 1.0);
    edge *= mix(1.0, 1.0 - 0.45 * dot(c * c, c * c) * 0.5, 0.5);
  }
  vec2 at = p * source.xy;
  float row = floor(at.y - 0.5);
  float d = at.y - 0.5 - row;
  vec3 c = beam(line_at(at.x, row), d) + beam(line_at(at.x, row + 1.0), 1.0 - d);

  if (more.y > 0.0) {  // the glow: light scattered in the glass
    vec3 g = vec3(0.0);
    float weights = 0.0;
    vec2 dot_size = vec2(1.0 / source.z, 1.0 / source.y);
    for (int i = 0; i < 16; ++i) {
      float a = float(i) * 2.39996;
      float r = 1.05 * sqrt(float(i) + 0.5);
      float near = exp(-r * r / 4.0);  // (fading out, so that no edge shows on black)
      weights += near;
      g += near * light(texture(picture, clamp(p + dot_size * r * vec2(cos(a), sin(a)), vec2(0.0), vec2(1.0))).rgb);
    }
    c = mix(c, g / weights, more.y);
  }

  float stripe = mod(floor(uv.x * target.x / target.z), 3.0);
  vec3 mask = vec3(1.0 - look.z);
  if (stripe < 0.5) mask.r += 3.0 * look.z;
  else if (stripe < 1.5) mask.g += 3.0 * look.z;
  else mask.b += 3.0 * look.z;
  c *= mask * more.w;

  c = pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.4)) * edge;
  color = vec4(c * source.w, source.w * (more.z > 0.0 ? clamp(edge * 4.0, 0.0, 1.0) : 1.0));
}
