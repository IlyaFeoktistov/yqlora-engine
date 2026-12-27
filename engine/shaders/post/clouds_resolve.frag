#version 450

// Облака по кадрам (CloudsPass): шаги марша в каждом кадре сдвинуты шумом,
// а прошлые кадры, перенесённые по повороту камеры (облака далеко, сдвиг
// камеры им не важен), их усредняют. Прошлое ограничено коробкой соседей
// этого кадра: где облака ушли, следа нет.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D current;
layout(set = 2, binding = 1) uniform sampler2D history;

// Повторяет CloudsResolveUniforms в CloudsPass.cpp.
layout(set = 2, binding = 2, std140) uniform CloudsResolve {
    // Из NDC этого кадра в NDC прошлого для направлений (без сдвига камеры).
    mat4 reprojection;
    // Доля прошлого; 0 - прошлого нет.
    float historyWeight;
} resolve;

layout(location = 0) out vec4 fragColor;

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    ivec2 last = textureSize(current, 0) - 1;
    vec4 center = texelFetch(current, pixel, 0);
    if (resolve.historyWeight <= 0.0) {
        fragColor = center;
        return;
    }
    vec4 lo = center;
    vec4 hi = center;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            vec4 neighbour = texelFetch(current, clamp(pixel + ivec2(x, y), ivec2(0), last), 0);
            lo = min(lo, neighbour);
            hi = max(hi, neighbour);
        }
    }
    vec4 previous = resolve.reprojection * vec4(vUv * 2.0 - 1.0, 1.0, 1.0);
    vec2 previousUv = previous.xy / previous.w * 0.5 + 0.5;
    if (previous.w <= 0.0 || any(lessThan(previousUv, vec2(0.0))) || any(greaterThan(previousUv, vec2(1.0)))) {
        fragColor = center;
        return;
    }
    vec4 past = clamp(texture(history, previousUv), lo, hi);
    fragColor = mix(center, past, resolve.historyWeight);
}
