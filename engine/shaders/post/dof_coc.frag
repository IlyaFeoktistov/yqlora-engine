#version 450

// Глубина резкости, шаг 1: кадр вдвое меньше, в альфе - кружок нерезкости
// со знаком (dof.glsl), в пикселях этого размера.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D hdrColor;
layout(set = 2, binding = 1) uniform sampler2D sceneDepth;

#include "dof.glsl"

layout(location = 0) out vec4 fragColor;

void main()
{
    // Ближайшая из четырёх глубин: передний предмет не теряет кружок на краю.
    ivec2 full = ivec2(gl_FragCoord.xy) * 2;
    ivec2 last = textureSize(sceneDepth, 0) - 1;
    float depth = 1.0;
    for (int y = 0; y < 2; ++y) {
        for (int x = 0; x < 2; ++x) {
            depth = min(depth, texelFetch(sceneDepth, min(full + ivec2(x, y), last), 0).r);
        }
    }
    fragColor = vec4(texture(hdrColor, vUv).rgb, circleOfConfusion(viewDistance(vUv, depth)));
}
