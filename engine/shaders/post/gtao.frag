#version 450

// Затенение окружением, шаг 1: GTAO (Jimenez и др., "Practical Real-Time
// Strategies for Accurate Indirect Occlusion", 2016; раскладка как в
// XeGTAO). Вокруг пикселя берутся несколько плоскостей через луч взгляда;
// в каждой по глубине ищутся два горизонта, выше которых видно небо, и
// видимость считается интегралом косинуса по открытой дуге. Нормаль - по
// глубине соседей. Выход - сырой тексель (occlusion.glsl) с шумом, его
// сглаживает gtao_denoise.frag и TAA.
layout(set = 2, binding = 0) uniform sampler2D sceneDepth;

#include "gtao.glsl"

layout(location = 0) out vec4 fragColor;

const float kPi = 3.14159265;
const float kHalfPi = 1.57079633;
// Первый шаг не ближе этого (пиксели): ближе - сам пиксель.
const float kMinStepPixels = 1.3;
// Защита от деления на ноль у точки в плоскости камеры, метры.
const float kMinViewDepth = 1e-4;
// Радиус меньше пикселя - затенять нечего.
const float kMinRadiusPixels = 1.0;
// Шаги ближе к пикселю гуще: доля радиуса - квадрат доли шага.
const float kStepDistribution = 2.0;
// Золотое сечение: сдвиг шума шагов от плоскости к плоскости.
const float kGoldenRatio = 0.618034;
// Сдвиг шума на кадр круга TAA (Jimenez): кадры круга не повторяют друг друга.
const float kNoisePhaseShift = 5.588238;
// Шум шагов - тот же шум в другом месте, чтобы не совпадал с шумом плоскостей.
const vec2 kStepNoiseShift = vec2(17.0, 31.0);

// Шум Jimenez (interleaved gradient noise): соседние пиксели расходятся
// сильно, и размытие 5 x 5 его убирает.
float gradientNoise(vec2 pixel)
{
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
}

// Точка вида в пикселе pixel глубины; вне кадра - nothing.
vec3 viewAt(ivec2 pixel, vec3 nothing)
{
    if (any(lessThan(pixel, ivec2(0))) || any(greaterThanEqual(pixel, ivec2(gtao.depthSize)))) {
        return nothing;
    }

    return viewPosition(pixel, texelFetch(sceneDepth, pixel, 0).r);
}

// Нормаль в виде по соседям: с каждой оси - сосед, ближайший по глубине,
// чтобы на краю предмета не взять разность с фоном.
vec3 viewNormal(ivec2 pixel, vec3 center)
{
    vec3 left = viewAt(pixel - ivec2(1, 0), center);
    vec3 right = viewAt(pixel + ivec2(1, 0), center);
    vec3 down = viewAt(pixel - ivec2(0, 1), center);
    vec3 up = viewAt(pixel + ivec2(0, 1), center);
    vec3 alongX = abs(right.z - center.z) < abs(center.z - left.z) ? right - center : center - left;
    vec3 alongY = abs(up.z - center.z) < abs(center.z - down.z) ? up - center : center - down;
    vec3 normal = normalize(cross(alongX, alongY));

    return dot(normal, -center) < 0.0 ? -normal : normal;
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy) * gtao.scale;
    float depth = texelFetch(sceneDepth, pixel, 0).r;
    if (isSky(depth)) {
        fragColor = YQLORA_NO_OCCLUSION;
        return;
    }
    vec3 center = viewPosition(pixel, depth);
    vec3 toView = normalize(-center);
    vec3 normal = viewNormal(pixel, center);
    mat3 toWorld = mat3(gtao.viewToWorld);
    float radiusPixels = gtao.radius * gtao.pixelsPerMetre / max(-center.z, kMinViewDepth);
    if (radiusPixels < kMinRadiusPixels) {
        fragColor = packOcclusion(1.0, toWorld * normal, length(center));
        return;
    }

    vec2 noisePixel = vec2(pixel) + kNoisePhaseShift * gtao.noisePhase;
    float sliceNoise = gradientNoise(noisePixel);
    float stepNoise = gradientNoise(noisePixel.yx + kStepNoiseShift);
    float minStep = kMinStepPixels / radiusPixels;
    vec2 pixelCenter = vec2(pixel) + 0.5;

    float visibility = 0.0;
    vec3 bentNormal = vec3(0.0);
    for (int slice = 0; slice < gtao.directions; ++slice) {
        float angle = (float(slice) + sliceNoise) * kPi / float(gtao.directions);
        vec2 direction = vec2(cos(angle), sin(angle));
        // Плоскость через луч взгляда и direction на экране: её ось и
        // проекция нормали на неё.
        vec3 along = vec3(direction, 0.0);
        vec3 across = along - dot(along, toView) * toView;
        vec3 axis = normalize(cross(along, toView));
        vec3 projected = normal - axis * dot(normal, axis);
        float projectedLength = length(projected);
        float side = dot(across, projected) >= 0.0 ? 1.0 : -1.0;
        float cosNormal = clamp(dot(projected, toView) / projectedLength, 0.0, 1.0);
        float n = side * acos(cosNormal);

        // Ниже касательной плоскости горизонт не опускается.
        float lowest0 = cos(n + kHalfPi);
        float lowest1 = cos(n - kHalfPi);
        float horizon0 = lowest0;
        float horizon1 = lowest1;
        for (int step = 0; step < gtao.steps; ++step) {
            float noise = fract(stepNoise + float(slice + step * gtao.directions) * kGoldenRatio);
            float share = pow((float(step) + noise) / float(gtao.steps), kStepDistribution) + minStep;
            vec2 offset = share * radiusPixels * direction;
            vec3 sample0 = viewAt(ivec2(floor(pixelCenter + offset)), center);
            vec3 sample1 = viewAt(ivec2(floor(pixelCenter - offset)), center);
            vec3 delta0 = sample0 - center;
            vec3 delta1 = sample1 - center;
            float distance0 = length(delta0);
            float distance1 = length(delta1);
            if (distance0 > 0.0) {
                float weight = clamp(distance0 * gtao.falloffScale + gtao.falloffBias, 0.0, 1.0);
                horizon0 = max(horizon0, mix(lowest0, dot(delta0 / distance0, toView), weight));
            }
            if (distance1 > 0.0) {
                float weight = clamp(distance1 * gtao.falloffScale + gtao.falloffBias, 0.0, 1.0);
                horizon1 = max(horizon1, mix(lowest1, dot(delta1 / distance1, toView), weight));
            }
        }
        // Углы горизонтов от луча взгляда, не дальше полусферы над нормалью.
        float h0 = -acos(clamp(horizon1, -1.0, 1.0));
        float h1 = acos(clamp(horizon0, -1.0, 1.0));
        h0 = n + clamp(h0 - n, -kHalfPi, kHalfPi);
        h1 = n + clamp(h1 - n, -kHalfPi, kHalfPi);
        float sinN = sin(n);
        float arc0 = (cosNormal + 2.0 * h0 * sinN - cos(2.0 * h0 - n)) / 4.0;
        float arc1 = (cosNormal + 2.0 * h1 * sinN - cos(2.0 * h1 - n)) / 4.0;
        visibility += projectedLength * (arc0 + arc1);

        // Средняя открытая видимость по дуге: изогнутая нормаль плоскости.
        float t0 = (6.0 * sin(h0 - n) - sin(3.0 * h0 - n) + 6.0 * sin(h1 - n) - sin(3.0 * h1 - n) + 16.0 * sinN
                    - 3.0 * (sin(h0 + n) + sin(h1 + n)))
                   / 12.0;
        float t1 = (-cos(3.0 * h0 - n) - cos(3.0 * h1 - n) + 8.0 * cos(n) - 3.0 * (cos(h0 + n) + cos(h1 + n))) / 12.0;
        bentNormal += projectedLength * (normalize(across) * t0 + toView * t1);
    }
    visibility = clamp(visibility / float(gtao.directions), 0.0, 1.0);
    bentNormal = dot(bentNormal, bentNormal) > 0.0 ? normalize(bentNormal) : normal;
    fragColor = packOcclusion(visibility, toWorld * bentNormal, length(center));
}
