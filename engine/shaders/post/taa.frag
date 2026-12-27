#version 450

// Сглаживание по кадрам (TAA): кадр нарисован со сдвигом проекции меньше
// пикселя, разным в каждом кадре; история прошлых кадров, перенесённая по
// векторам движения, смешивается с ним, и за несколько кадров пиксель
// становится средним по своей площади. История ограничивается цветами
// соседей этого кадра (там, где открылось новое, её нет), читается
// фильтром Катмулла-Рома (не мылится), а смешивание взвешено по яркости
// (яркие точки не мерцают). В альфе выхода - log2 экспозиции кадра: в
// следующем кадре история пересчитывается под новую экспозицию.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D current;
layout(set = 2, binding = 1) uniform sampler2D history;
layout(set = 2, binding = 2) uniform sampler2D velocity;
layout(set = 2, binding = 3) uniform sampler2D sceneDepth;
layout(set = 2, binding = 4) uniform sampler2D drawnExposure;

// Повторяет TaaUniforms в TaaPass.cpp.
layout(set = 2, binding = 5, std140) uniform Taa {
    // Из точки этого кадра (NDC и глубина, без дрожания) в прошлый: сдвиг
    // там, где векторов нет (небо).
    mat4 reprojection;
    float sharpness;
    // 1 - истории нет: выход - сам кадр.
    int fresh;
} taa;

layout(location = 0) out vec4 fragColor;

// DepthPrepass::kNoVelocity: пиксель без вектора.
const float kNoVelocity = 64.0;
// Доля этого кадра в смеси.
const float kCurrentWeight = 0.1;
// Ширина ограничения истории в средних отклонениях цвета соседей.
const float kVarianceClip = 1.25;

float luma(vec3 color)
{
    return dot(color, vec3(0.2126, 0.7152, 0.0722));
}

vec3 toYCoCg(vec3 color)
{
    return vec3(
        dot(color, vec3(0.25, 0.5, 0.25)),
        dot(color, vec3(0.5, 0.0, -0.5)),
        dot(color, vec3(-0.25, 0.5, -0.25))
    );
}

vec3 fromYCoCg(vec3 color)
{
    return vec3(color.x + color.y - color.z, color.x + color.z, color.x - color.y - color.z);
}

// Сдвигает точку к середине коробки lo..hi, пока она не окажется внутри.
vec3 clipToBox(vec3 point, vec3 lo, vec3 hi)
{
    vec3 center = 0.5 * (hi + lo);
    vec3 extent = 0.5 * (hi - lo) + 1e-5;
    vec3 offset = point - center;
    vec3 ratio = abs(offset / extent);
    float largest = max(ratio.x, max(ratio.y, ratio.z));

    return largest > 1.0 ? center + offset / largest : point;
}

// Катмулл-Ром по пяти линейным выборкам (Jimenez, "Filmic SMAA", 2016).
vec3 historyCatmullRom(vec2 uv, vec2 size)
{
    vec2 position = uv * size;
    vec2 center = floor(position - 0.5) + 0.5;
    vec2 f = position - center;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    vec2 w3 = f * f * (-0.5 + 0.5 * f);
    vec2 w12 = w1 + w2;
    vec2 at0 = (center - 1.0) / size;
    vec2 at3 = (center + 2.0) / size;
    vec2 at12 = (center + w2 / w12) / size;
    float weights[5] = float[](w12.x * w0.y, w0.x * w12.y, w12.x * w12.y, w3.x * w12.y, w12.x * w3.y);
    vec3 sum = texture(history, vec2(at12.x, at0.y)).rgb * weights[0];
    sum += texture(history, vec2(at0.x, at12.y)).rgb * weights[1];
    sum += texture(history, at12).rgb * weights[2];
    sum += texture(history, vec2(at3.x, at12.y)).rgb * weights[3];
    sum += texture(history, vec2(at12.x, at3.y)).rgb * weights[4];
    float total = weights[0] + weights[1] + weights[2] + weights[3] + weights[4];

    return max(sum / total, vec3(0.0));
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    ivec2 last = textureSize(current, 0) - 1;
    vec2 size = vec2(textureSize(current, 0));
    vec2 uv = (vec2(pixel) + 0.5) / size;
    vec3 color = texelFetch(current, pixel, 0).rgb;
    float exposure = texelFetch(drawnExposure, ivec2(0), 0).r;

    // Соседи 3 x 3: границы цвета для истории, ближайшая глубина (вектор
    // края берётся у переднего предмета) и крест для резкости.
    vec3 lo = vec3(1e30);
    vec3 hi = vec3(-1e30);
    vec3 sum = vec3(0.0);
    vec3 sumSquares = vec3(0.0);
    vec3 cross = vec3(0.0);
    float closest = 1.0;
    ivec2 closestPixel = pixel;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            ivec2 at = clamp(pixel + ivec2(x, y), ivec2(0), last);
            vec3 neighbour = texelFetch(current, at, 0).rgb;
            vec3 coords = toYCoCg(neighbour);
            lo = min(lo, coords);
            hi = max(hi, coords);
            sum += coords;
            sumSquares += coords * coords;
            if (abs(x) + abs(y) == 1) {
                cross += neighbour;
            }
            float depth = texelFetch(sceneDepth, at, 0).r;
            if (depth < closest) {
                closest = depth;
                closestPixel = at;
            }
        }
    }
    vec3 sharpened = max(color + (color - cross * 0.25) * taa.sharpness, vec3(0.0));
    if (taa.fresh != 0) {
        fragColor = vec4(sharpened, log2(exposure));
        return;
    }

    vec2 motion = texelFetch(velocity, closestPixel, 0).rg;
    if (motion.x >= 0.5 * kNoVelocity) {
        vec4 previous = taa.reprojection * vec4(uv * 2.0 - 1.0, closest, 1.0);
        motion = uv - (previous.xy / previous.w * 0.5 + 0.5);
    }
    vec2 historyUv = uv - motion;
    if (any(lessThan(historyUv, vec2(0.0))) || any(greaterThan(historyUv, vec2(1.0)))) {
        fragColor = vec4(sharpened, log2(exposure));
        return;
    }

    float historyExposure = exp2(texture(history, historyUv).a);
    vec3 past = historyCatmullRom(historyUv, size) * (exposure / max(historyExposure, 1e-30));
    vec3 mean = sum / 9.0;
    vec3 deviation = sqrt(max(sumSquares / 9.0 - mean * mean, vec3(0.0)));
    vec3 clipLo = max(lo, mean - deviation * kVarianceClip);
    vec3 clipHi = min(hi, mean + deviation * kVarianceClip);
    past = max(fromYCoCg(clipToBox(toYCoCg(past), clipLo, clipHi)), vec3(0.0));

    float currentWeight = kCurrentWeight / (1.0 + luma(sharpened));
    float pastWeight = (1.0 - kCurrentWeight) / (1.0 + luma(past));
    vec3 result = (sharpened * currentWeight + past * pastWeight) / (currentWeight + pastWeight);
    fragColor = vec4(result, log2(exposure));
}
