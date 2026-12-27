#version 450

// Объёмный туман, шаг 2: свет и ослабление ячеек вдоль луча от камеры до
// дальнего края среза fogSlice.slice. В каждой ячейке свет рассеивается и гаснет
// одновременно (Hillaire, "Physically Based and Unified Volumetric Rendering
// in Frostbite", 2015): её вклад - S (1 - exp(-sigma d)) / sigma.
layout(set = 2, binding = 0) uniform sampler3D injected;

#include "fog.glsl"

layout(location = 0) out vec4 fragColor;

// Оптическая толщина, ниже которой ячейка - просто S d (иначе деление
// почти нуля на почти ноль теряет точность).
const float kThinCell = 1e-4;

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    float rayScale = fogRayScale(fogRay(gl_FragCoord.xy));
    float slices = float(fog.slices);
    vec3 scattered = vec3(0.0);
    float transmittance = 1.0;
    for (int i = 0; i <= fogSlice.slice; ++i) {
        vec4 cell = texelFetch(injected, ivec3(pixel, i), 0);
        float cellLength = (fogSliceDepth(float(i + 1), fog.distance, slices) - fogSliceDepth(float(i), fog.distance, slices))
                       * rayScale;
        float thickness = cell.a * cellLength;
        float passed = exp(-thickness);
        float path = thickness < kThinCell ? cellLength : (1.0 - passed) / cell.a;
        scattered += transmittance * cell.rgb * path;
        transmittance *= passed;
    }
    fragColor = vec4(scattered, transmittance);
}
