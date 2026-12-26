#version 450

// Размытие в движении, шаг 1: самый длинный смаз в плитке tileSize x tileSize.
layout(set = 2, binding = 0) uniform sampler2D velocity;
layout(set = 2, binding = 1) uniform sampler2D sceneDepth;

#include "motion_blur.glsl"

layout(location = 0) out vec4 fragColor;

void main()
{
    ivec2 size = textureSize(velocity, 0);
    ivec2 first = ivec2(gl_FragCoord.xy) * motionBlur.tileSize;
    vec2 longest = vec2(0.0);
    for (int y = 0; y < motionBlur.tileSize; ++y) {
        for (int x = 0; x < motionBlur.tileSize; ++x) {
            ivec2 pixel = min(first + ivec2(x, y), size - 1);
            vec2 blur = blurAt(velocity, sceneDepth, pixel, vec2(size));
            if (dot(blur, blur) > dot(longest, longest)) {
                longest = blur;
            }
        }
    }
    fragColor = vec4(longest, 0.0, 1.0);
}
