#version 450

// Замер яркости для автоэкспозиции, вдвое меньше кадра: логарифм яркости в
// нитах (экспозиция, с которой нарисован кадр, снимается) с весом по маске
// замера. Цепочка уменьшения потом усредняет и логарифм, и вес; их
// отношение - средний логарифм яркости кадра.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D hdrColor;
layout(set = 2, binding = 1) uniform sampler2D drawnExposure;

// Повторяет MeteringUniforms в ExposurePass.cpp.
layout(set = 2, binding = 2, std140) uniform Metering {
    // ExposureMetering: 0 - весь кадр, 1 - середина важнее, 2 - только середина.
    int mode;
    // Ширина кадра к высоте: маска круглая.
    float aspect;
} metering;

layout(location = 0) out vec4 fragColor;

// Ниже этого - чёрное: логарифм нуля не бывает.
const float kMinLuminance = 1e-4;
// Середина важнее: вес exp(-d^2 * k), у края кадра по высоте около 0.14.
const float kCenterFalloff = 8.0;
// Только середина: круг такого радиуса в долях высоты кадра.
const float kSpotRadius = 0.1;
// Вес вне круга: не ноль, чтобы в кадре без середины было из чего мерить.
const float kOutsideSpot = 1e-4;

void main()
{
    vec3 color = texture(hdrColor, vUv).rgb / max(texelFetch(drawnExposure, ivec2(0), 0).r, 1e-30);
    float luminance = max(dot(color, vec3(0.2126, 0.7152, 0.0722)), kMinLuminance);
    vec2 offset = (vUv - 0.5) * vec2(metering.aspect, 1.0);
    float distance2 = dot(offset, offset);
    float weight = 1.0;
    if (metering.mode == 1) {
        weight = exp(-distance2 * kCenterFalloff);
    } else if (metering.mode == 2) {
        weight = distance2 < kSpotRadius * kSpotRadius ? 1.0 : kOutsideSpot;
    }
    fragColor = vec4(log2(luminance) * weight, weight, 0.0, 1.0);
}
