#version 450

// Размытие в движении, шаг 3: сбор вдоль самого длинного смаза соседних
// плиток (McGuire и др., "A Reconstruction Filter for Plausible Motion
// Blur", 2012). Выборка добавляет свой цвет, если её смаз дотягивается до
// пикселя или смаз пикселя - до неё; что ближе к камере, то перекрывает
// дальнее (мягкое сравнение глубин). Неподвижный фон остаётся резким, а
// смаз движущегося предмета заходит на него.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D color;
layout(set = 2, binding = 1) uniform sampler2D velocity;
layout(set = 2, binding = 2) uniform sampler2D sceneDepth;
layout(set = 2, binding = 3) uniform sampler2D neighbors;

#include "motion_blur.glsl"

layout(location = 0) out vec4 fragColor;

// Ширина перехода, в метрах, на которой одна глубина считается ближе другой.
const float kSoftDepth = 0.1;
// Короче полупикселя смаза не видно.
const float kVisible = 0.5;

float viewDistance(ivec2 pixel, vec2 size)
{
    vec2 uv = (vec2(pixel) + 0.5) / size;
    vec4 point = motionBlur.inverseProjection * vec4(uv * 2.0 - 1.0, texelFetch(sceneDepth, pixel, 0).r, 1.0);

    return -point.z / point.w;
}

float closer(float a, float b)
{
    return clamp(1.0 - (a - b) / kSoftDepth, 0.0, 1.0);
}

float cone(float distance, float len)
{
    return clamp(1.0 - distance / max(len, kVisible), 0.0, 1.0);
}

float cylinder(float distance, float len)
{
    return 1.0 - smoothstep(0.95 * len, 1.05 * len, distance);
}

// Сдвиг выборок на долю шага, свой у пикселя: полосы превращаются в шум,
// который сглаживает TAA.
float jitter(ivec2 pixel)
{
    return fract(52.9829189 * fract(dot(vec2(pixel), vec2(0.06711056, 0.00583715)))) - 0.5;
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec2 size = vec2(textureSize(color, 0));
    vec4 center = texelFetch(color, pixel, 0);
    vec2 longest = texelFetch(neighbors, pixel / motionBlur.tileSize, 0).rg;
    if (length(longest) < kVisible) {
        fragColor = center;
        return;
    }
    vec2 own = blurAt(velocity, sceneDepth, pixel, size);
    float ownLength = length(own);
    float ownDistance = viewDistance(pixel, size);
    float weight = 1.0 / max(ownLength, kVisible);
    vec3 sum = center.rgb * weight;
    float offset = jitter(pixel);
    ivec2 last = ivec2(size) - 1;
    for (int i = 0; i < motionBlur.samples; ++i) {
        float t = mix(-1.0, 1.0, (float(i) + offset + 1.0) / float(motionBlur.samples + 1));
        ivec2 at = clamp(ivec2(vec2(pixel) + longest * t * 0.5), ivec2(0), last);
        float distance = length(vec2(at - pixel));
        float atDistance = viewDistance(at, size);
        float atLength = length(blurAt(velocity, sceneDepth, at, size));
        float front = closer(atDistance, ownDistance);
        float back = closer(ownDistance, atDistance);
        float contribution = front * cone(distance, atLength) + back * cone(distance, ownLength)
                             + cylinder(distance, atLength) * cylinder(distance, ownLength) * 2.0;
        weight += contribution;
        sum += texelFetch(color, at, 0).rgb * contribution;
    }
    fragColor = vec4(sum / weight, center.a);
}
