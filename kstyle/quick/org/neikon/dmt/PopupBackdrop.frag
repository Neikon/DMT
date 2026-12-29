#version 310 es
// SPDX-License-Identifier: GPL-2.0-or-later
// Frosted-glass finish for in-window popup backdrops: subtle chromatic
// dispersion plus animated grain over the blurred capture.
// Precompiled to PopupBackdrop.qsb with:
// qsb --glsl "310 es,120,330" -o PopupBackdrop.qsb PopupBackdrop.frag
precision highp float;
layout(location = 0) in vec2 qt_TexCoord0;
layout(binding = 0) uniform sampler2D source;
layout(std140, binding = 1) uniform Params { float time; };
layout(location = 0) out vec4 fragColor;
void main() {
    vec2 dir = (qt_TexCoord0 - vec2(0.5)) * 2.0;
    vec3 col;
    col.r = texture(source, qt_TexCoord0 + dir * 0.0055).r;
    col.g = texture(source, qt_TexCoord0 + dir * 0.002).g;
    col.b = texture(source, qt_TexCoord0 - dir * 0.0015).b;
    float alpha = texture(source, qt_TexCoord0).a;
    float grain = fract(sin(dot(gl_FragCoord.xy + fract(time) * 137.0,
                                vec2(12.9898, 78.233))) * 43758.5453) - 0.5;
    fragColor = vec4(col + grain * 0.035, alpha);
}
