#version 450

// Расстояние до камеры поверхности в каждом пикселе кадра (по глубине):
// по нему shade() узнаёт, что текстура экранного GI посчитана для него, а
// не для того, что за ним (прозрачное, частицы).
layout(set = 2, binding = 0) uniform sampler2D sceneDepth;

#include "ssgi.glsl"

layout(location = 0) out vec4 fragColor;

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    float depth = texelFetch(sceneDepth, pixel, 0).r;
    vec3 world = ssgiWorld((vec2(pixel) + 0.5) / ssgi.depthSize, depth);
    fragColor = vec4(ssgiSky(depth) ? 0.0 : length(world - ssgi.cameraPosition));
}
